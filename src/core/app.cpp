// SPDX-License-Identifier: MIT
#include "app.hpp"

#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <system_error>
#include <unordered_map>

#include "python.hpp"
#include "render.hpp"
#include "sql.hpp"
#include "util.hpp"

#ifndef DAG2DRAWIO_VERSION
#define DAG2DRAWIO_VERSION "dev"
#endif

namespace d2d {

const char* const kVersion = DAG2DRAWIO_VERSION;

const char* modeName(Mode m) {
    switch (m) {
        case Mode::Sql: return "sql";
        case Mode::Dag: return "dag";
        default: return "all";
    }
}

bool parseMode(const std::string& text, Mode& mode) {
    std::string t = toLower(text);
    if (t == "all" || t == "both") mode = Mode::All;
    else if (t == "sql") mode = Mode::Sql;
    else if (t == "dag" || t == "dags" || t == "python" || t == "py") mode = Mode::Dag;
    else return false;
    return true;
}

bool useTaskSql(const Options& opt) {
    if (opt.taskSql >= 0) return opt.taskSql != 0;
    return opt.mode != Mode::Dag;
}

namespace fs = std::filesystem;

namespace {

std::string fileName(const std::string& path) {
    size_t p = path.find_last_of('/');
    return p == std::string::npos ? path : path.substr(p + 1);
}

std::string fileStem(const std::string& path) {
    std::string n = fileName(path);
    size_t d = n.rfind('.');
    return d == std::string::npos || d == 0 ? n : n.substr(0, d);
}

std::string normalizeSlashes(std::string s) {
    for (auto& c : s) {
        if (c == '\\') c = '/';
    }
    while (startsWith(s, "./")) s.erase(0, 2);
    return s;
}

// ---------------------------------------------------------------------------
// SQL lineage
// ---------------------------------------------------------------------------
struct SqlContext {
    Graph* g;
    bool queries;
    int queryCounter = 0;
};

std::string tableId(const std::string& name) { return "tbl:" + name; }

void addTableNode(Graph& g, const std::string& name, bool view, bool temp, bool ephemeral) {
    Node& n = g.addNode(tableId(name), view ? NodeKind::View : NodeKind::Table, name);
    if (view) n.kind = NodeKind::View;
    if (ephemeral) n.variant = "ephemeral";
    else if (temp && n.variant.empty()) n.variant = "temp";
    if (n.tooltip.empty()) n.tooltip = name;
}

void addSqlAnalysis(SqlContext& ctx, const SqlAnalysis& a, const std::string& file, const std::string& via) {
    Graph& g = *ctx.g;
    for (const auto& st : a.statements) {
        std::string loc = file + ":" + std::to_string(st.line);
        std::vector<std::string> srcIds, dstIds;
        for (const auto& s : st.sources) {
            addTableNode(g, s, false, false, false);
            srcIds.push_back(tableId(s));
        }
        for (const auto& s : st.externalSources) {
            Node& n = g.addNode("ext:" + s, NodeKind::External, s);
            n.tooltip = s;
            srcIds.push_back(n.id);
        }
        for (const auto& t : st.targets) {
            bool ephemeral = st.targetIsTemp && st.kind.rfind("dbt", 0) == 0;
            addTableNode(g, t, st.targetIsView, st.targetIsTemp, ephemeral);
            Node* n = g.find(tableId(t));
            Graph::addFile(*n, loc);
            dstIds.push_back(tableId(t));
        }
        for (const auto& t : st.externalTargets) {
            Node& n = g.addNode("ext:" + t, NodeKind::External, t);
            n.tooltip = t;
            dstIds.push_back(n.id);
        }
        if (st.isQuery) {
            if (!ctx.queries || srcIds.empty()) continue;
            ++ctx.queryCounter;
            std::string label = via.empty() ? fileName(file) + ":" + std::to_string(st.line) : via;
            Node& q = g.addNode("q:" + loc + (via.empty() ? "" : "#" + via), NodeKind::Query, label);
            q.subtitle = "SELECT";
            Graph::addFile(q, loc);
            dstIds.push_back(q.id);
        }
        std::string label = st.kind + (via.empty() ? "" : " · " + via);
        for (auto& s : srcIds) {
            for (auto& d : dstIds) g.addEdge(s, d, EdgeKind::Lineage, label, loc);
        }
    }
}

void classifyTables(Graph& g) {
    std::unordered_map<std::string, int> in, out;
    for (const auto& e : g.edges()) {
        if (e.kind == EdgeKind::Lineage || e.kind == EdgeKind::TaskWrite) ++in[e.to];
        if (e.kind == EdgeKind::Lineage || e.kind == EdgeKind::TaskRead) ++out[e.from];
    }
    for (auto& n : g.nodes()) {
        if (n.kind != NodeKind::Table) continue;
        if (n.variant == "temp" || n.variant == "ephemeral") continue;
        int i = in[n.id], o = out[n.id];
        if (i == 0 && o > 0) n.variant = "source";
        else if (i > 0 && o == 0) n.variant = "final";
        else n.variant = "intermediate";
    }
}

void groupLineage(Graph& g, const std::string& mode) {
    if (mode == "none") return;
    std::vector<std::pair<std::string, std::string>> assign;  // node id -> container
    for (auto& n : g.nodes()) {
        if (n.kind != NodeKind::Table && n.kind != NodeKind::View && n.kind != NodeKind::Query) continue;
        if (mode == "file") {
            if (n.files.empty()) continue;
            std::string f = n.files[0];
            size_t colon = f.rfind(':');
            if (colon != std::string::npos) f = f.substr(0, colon);
            assign.emplace_back(n.id, "file:" + f);
        } else {
            if (n.kind == NodeKind::Query) continue;
            const std::string name = n.id.substr(4);
            // Split on the last dot that is outside {{ }} placeholders.
            int depth = 0;
            size_t cut = std::string::npos;
            for (size_t i = 0; i < name.size(); ++i) {
                if (name.compare(i, 2, "{{") == 0) ++depth;
                if (name.compare(i, 2, "}}") == 0) --depth;
                if (name[i] == '.' && depth == 0) cut = i;
            }
            if (cut == std::string::npos || cut == 0) continue;
            assign.emplace_back(n.id, "schema:" + name.substr(0, cut));
        }
    }
    for (auto& a : assign) {
        std::string label = a.second.substr(a.second.find(':') + 1);
        Node& c = g.addNode(a.second, NodeKind::Schema, label);
        c.subtitle = mode == "file" ? "file" : "schema";
        Node* n = g.find(a.first);
        n->parent = a.second;
        if (mode != "file") {
            std::string name = n->id.substr(4);
            n->label = name.substr(label.size() + 1);
        }
    }
}

// ---------------------------------------------------------------------------
// DAG pages
// ---------------------------------------------------------------------------
struct GlobalDag {
    PyDag dag;
    std::string key;
    std::string file;     // display path
    std::string absFile;  // absolute path of the .py file
};

struct TaskSql {
    std::vector<std::pair<SqlAnalysis, std::string>> analyses;  // analysis, location
    std::vector<std::string> missingFiles;
};

class DagBuilder {
public:
    DagBuilder(const std::vector<SourceFile>& files, const Options& opt, SqlContext& sqlCtx)
        : files_(files), opt_(opt), sqlCtx_(sqlCtx) {}

    std::vector<GlobalDag> dags;
    std::vector<std::pair<PyRef, PyRef>> deps;  // global dag indices

    void addFile(const SourceFile& f, PyAnalysis&& a) {
        int base = static_cast<int>(dags.size());
        for (auto& d : a.dags) {
            GlobalDag gd;
            gd.key = d.id;
            for (int n = 2; keys_.count(gd.key); ++n) gd.key = d.id + " (" + std::to_string(n) + ")";
            keys_.insert(gd.key);
            gd.dag = std::move(d);
            gd.file = f.path;
            gd.absFile = f.absPath;
            dags.push_back(std::move(gd));
        }
        for (auto& d : a.deps) {
            deps.push_back({PyRef{d.from.dag + base, d.from.id}, PyRef{d.to.dag + base, d.to.id}});
        }
        for (auto& ad : a.assetDeps) {
            if (ad.first.dag < 0) continue;
            assetDeps_.push_back({PyRef{ad.first.dag + base, ad.first.id}, ad.second});
        }
    }

    void resolveAssets() {
        std::map<std::string, PyRef> byName;
        for (size_t i = 0; i < dags.size(); ++i) {
            for (auto& t : dags[i].dag.tasks) {
                if (t.op.find("@asset") != std::string::npos || t.op.find("@multi_asset") != std::string::npos) {
                    byName.emplace(t.label, PyRef{static_cast<int>(i), t.id});
                }
            }
        }
        std::set<std::pair<PyRef, PyRef>> seen(deps.begin(), deps.end());
        for (auto& ad : assetDeps_) {
            auto it = byName.find(ad.second);
            if (it == byName.end() || it->second == ad.first) continue;
            if (seen.insert({it->second, ad.first}).second) deps.push_back({it->second, ad.first});
        }
    }

    void analyzeTaskSql() {
        if (!useTaskSql(opt_)) return;
        for (size_t i = 0; i < dags.size(); ++i) {
            for (auto& t : dags[i].dag.tasks) {
                TaskSql ts;
                std::string via = dags[i].dag.id + "." + t.id;
                std::string loc = dags[i].file + ":" + std::to_string(t.line);
                for (auto& f : t.sqlFiles) {
                    const SourceFile* sf = findSql(f, dags[i]);
                    if (sf) {
                        SqlAnalysis a = analyzeSql(sf->text, fileStem(sf->path));
                        ts.analyses.emplace_back(std::move(a), sf->path);
                    } else {
                        std::string text, found;
                        if (readFromDisk(f, dags[i], text, found)) {
                            SqlAnalysis a = analyzeSql(text, fileStem(f));
                            addSqlAnalysis(sqlCtx_, a, found, via);
                            ts.analyses.emplace_back(std::move(a), found);
                        } else {
                            ts.missingFiles.push_back(f);
                        }
                    }
                }
                for (auto& text : t.sqlTexts) {
                    if (!looksLikeSql(text)) continue;
                    SqlAnalysis a = analyzeSql(text, {});
                    if (a.statements.empty()) continue;
                    addSqlAnalysis(sqlCtx_, a, loc, via);
                    ts.analyses.emplace_back(std::move(a), loc);
                }
                if (!ts.analyses.empty() || !ts.missingFiles.empty()) taskSql_[{static_cast<int>(i), t.id}] = std::move(ts);
            }
        }
    }

    Graph buildPage(const std::vector<int>& members, const std::string& name) {
        Graph g;
        g.name = name;
        std::set<int> inPage(members.begin(), members.end());
        for (int di : members) {
            const GlobalDag& gd = dags[static_cast<size_t>(di)];
            const PyDag& d = gd.dag;
            std::string dagNode = "dag:" + gd.key;
            Node& dn = g.addNode(dagNode, NodeKind::Dag, d.id);
            std::vector<std::string> sub;
            if (!d.kind.empty() && d.kind != "Airflow DAG") sub.push_back(d.kind);
            if (!d.schedule.empty()) sub.push_back("schedule: " + d.schedule);
            dn.subtitle = join(sub, " · ");
            std::vector<std::string> tip;
            if (!d.description.empty()) tip.push_back(d.description);
            if (!d.tags.empty()) tip.push_back("tags: " + join(d.tags, ", "));
            dn.tooltip = join(tip, "\n");
            Graph::addFile(dn, gd.file + (d.line ? ":" + std::to_string(d.line) : std::string()));

            std::vector<PyGroup> groups = d.groups;
            std::stable_sort(groups.begin(), groups.end(), [](const PyGroup& a, const PyGroup& b) {
                return std::count(a.id.begin(), a.id.end(), '.') < std::count(b.id.begin(), b.id.end(), '.');
            });
            for (auto& gr : groups) {
                Node& n = g.addNode(dagNode + "/g:" + gr.id, NodeKind::Group, gr.label);
                n.parent = gr.parent.empty() ? dagNode : dagNode + "/g:" + gr.parent;
                n.subtitle = "task group";
                Graph::addFile(n, gd.file + ":" + std::to_string(gr.line));
            }
            for (auto& t : d.tasks) {
                Node& n = g.addNode(dagNode + "/t:" + t.id, NodeKind::Task, t.label);
                n.parent = t.group.empty() ? dagNode : dagNode + "/g:" + t.group;
                if (!g.has(n.parent)) n.parent = dagNode;
                n.subtitle = t.op + (t.mapped ? " [mapped]" : "");
                n.variant = t.variant;
                n.tooltip = t.doc;
                Graph::addFile(n, gd.file + ":" + std::to_string(t.line));
            }
        }
        // Dependencies
        for (auto& dep : deps) {
            if (!inPage.count(dep.first.dag) || !inPage.count(dep.second.dag)) continue;
            std::string a = refNode(g, dep.first), b = refNode(g, dep.second);
            if (a.empty() || b.empty()) continue;
            EdgeKind k = dep.first.dag == dep.second.dag ? EdgeKind::Dependency : EdgeKind::CrossDag;
            g.addEdge(a, b, k);
        }
        // Cross-DAG links, datasets, task SQL
        for (int di : members) {
            const GlobalDag& gd = dags[static_cast<size_t>(di)];
            std::string dagNode = "dag:" + gd.key;
            for (auto& ds : gd.dag.scheduleDatasets) {
                Node& n = g.addNode("ds:" + ds, NodeKind::Dataset, ds);
                n.tooltip = ds;
                g.addEdge(n.id, dagNode, EdgeKind::Dataset, "schedule");
            }
            for (auto& t : gd.dag.tasks) {
                std::string tn = dagNode + "/t:" + t.id;
                if (!t.externalDag.empty()) {
                    std::string src = externalDagNode(g, inPage, t.externalDag, t.externalTask);
                    g.addEdge(src, tn, EdgeKind::CrossDag, "waits for");
                }
                if (!t.triggerDag.empty()) {
                    std::string dst = externalDagNode(g, inPage, t.triggerDag, {});
                    g.addEdge(tn, dst, EdgeKind::CrossDag, "triggers");
                }
                for (auto& o : t.outlets) {
                    Node& n = g.addNode("ds:" + o, NodeKind::Dataset, o);
                    n.tooltip = o;
                    g.addEdge(tn, n.id, EdgeKind::Dataset);
                }
                for (auto& in : t.inlets) {
                    Node& n = g.addNode("ds:" + in, NodeKind::Dataset, in);
                    n.tooltip = in;
                    g.addEdge(n.id, tn, EdgeKind::Dataset);
                }
                auto it = taskSql_.find({di, t.id});
                if (it == taskSql_.end()) continue;
                for (auto& f : it->second.missingFiles) {
                    Node& n = g.addNode("ext:" + f, NodeKind::External, f);
                    n.tooltip = f + " (file not found)";
                    g.addEdge(n.id, tn, EdgeKind::TaskRead, "template");
                }
                for (auto& [analysis, loc] : it->second.analyses) {
                    for (auto& st : analysis.statements) {
                        for (auto& s : st.sources) {
                            addTableNode(g, s, false, false, false);
                            g.addEdge(tableId(s), tn, EdgeKind::TaskRead, st.kind, loc);
                        }
                        for (auto& s : st.externalSources) {
                            Node& n = g.addNode("ext:" + s, NodeKind::External, s);
                            n.tooltip = s;
                            g.addEdge(n.id, tn, EdgeKind::TaskRead, st.kind, loc);
                        }
                        for (auto& s : st.targets) {
                            addTableNode(g, s, st.targetIsView, st.targetIsTemp, false);
                            g.addEdge(tn, tableId(s), EdgeKind::TaskWrite, st.kind, loc);
                        }
                        for (auto& s : st.externalTargets) {
                            Node& n = g.addNode("ext:" + s, NodeKind::External, s);
                            n.tooltip = s;
                            g.addEdge(tn, n.id, EdgeKind::TaskWrite, st.kind, loc);
                        }
                    }
                }
            }
        }
        classifyTables(g);
        return g;
    }

    int taskCount() const {
        int n = 0;
        for (auto& d : dags) n += static_cast<int>(d.dag.tasks.size());
        return n;
    }

    int sqlTaskCount() const {
        int n = 0;
        for (auto& t : taskSql_) n += t.second.analyses.empty() ? 0 : 1;
        return n;
    }

private:
    const std::vector<SourceFile>& files_;
    const Options& opt_;
    SqlContext& sqlCtx_;
    std::set<std::string> keys_;
    std::vector<std::pair<PyRef, std::string>> assetDeps_;
    std::map<std::pair<int, std::string>, TaskSql> taskSql_;

    std::string refNode(const Graph& g, const PyRef& r) const {
        const std::string base = "dag:" + dags[static_cast<size_t>(r.dag)].key;
        std::string t = base + "/t:" + r.id;
        if (g.has(t)) return t;
        std::string gr = base + "/g:" + r.id;
        if (g.has(gr)) return gr;
        return {};
    }

    std::string externalDagNode(Graph& g, const std::set<int>& inPage, const std::string& dagId, const std::string& taskId) {
        for (int di : inPage) {
            const GlobalDag& gd = dags[static_cast<size_t>(di)];
            if (gd.dag.id != dagId) continue;
            std::string base = "dag:" + gd.key;
            if (!taskId.empty()) {
                for (auto& t : gd.dag.tasks) {
                    if (t.id == taskId || t.label == taskId) return base + "/t:" + t.id;
                }
                if (g.has(base + "/g:" + taskId)) return base + "/g:" + taskId;
            }
            return base;
        }
        std::string label = "DAG " + dagId + (taskId.empty() ? std::string() : "\n" + taskId);
        Node& n = g.addNode("xdag:" + dagId + (taskId.empty() ? "" : "/" + taskId), NodeKind::External, label);
        n.variant = "dag";
        n.tooltip = "DAG defined outside the scanned files";
        return n.id;
    }

    const SourceFile* findSql(const std::string& ref, const GlobalDag&) const {
        std::string r = normalizeSlashes(ref);
        const SourceFile* best = nullptr;
        for (auto& f : files_) {
            if (!f.isSql) continue;
            if (f.path == r || endsWith(f.path, "/" + r)) return &f;
            if (!best && fileName(f.path) == fileName(r)) best = &f;
        }
        return best;
    }

    bool readFromDisk(const std::string& ref, const GlobalDag& gd, std::string& text, std::string& found) const {
        if (gd.absFile.empty()) return false;
        std::vector<fs::path> candidates;
        fs::path base = pathFromUtf8(gd.absFile).parent_path();
        fs::path rel = pathFromUtf8(ref);
        if (rel.is_absolute()) candidates.push_back(rel);
        candidates.push_back(base / rel);
        candidates.push_back(base / "sql" / rel);
        for (auto& sp : gd.dag.templateSearchPath) {
            fs::path p = pathFromUtf8(sp);
            candidates.push_back(p.is_absolute() ? p / rel : base / p / rel);
        }
        for (auto& c : candidates) {
            std::error_code ec;
            if (fs::is_regular_file(c, ec) && readTextFile(c, text)) {
                found = normalizeSlashes(ref);
                return true;
            }
        }
        return false;
    }
};

bool wildcardMatch(const std::string& pattern, const std::string& text) {
    size_t p = 0, t = 0, star = std::string::npos, mark = 0;
    while (t < text.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || pattern[p] == text[t])) {
            ++p;
            ++t;
        } else if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            mark = t;
        } else if (star != std::string::npos) {
            p = star + 1;
            t = ++mark;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

bool excluded(const Options& opt, const std::string& path) {
    for (auto& e : opt.excludes) {
        std::string pat = normalizeSlashes(e);
        if (pat.find_first_of("*?") == std::string::npos) {
            if (path.find(pat) != std::string::npos) return true;
        } else if (wildcardMatch(pat, path) || wildcardMatch("*/" + pat, path) || wildcardMatch(pat, fileName(path))) {
            return true;
        }
    }
    return false;
}

const std::set<std::string>& skippedDirs() {
    static const std::set<std::string> s = {".git", ".hg", ".svn", "node_modules", "__pycache__", ".venv", "venv",
                                            ".tox", "dbt_packages", "target", ".idea", ".vscode", "site-packages",
                                            ".mypy_cache", ".pytest_cache", "logs", "dbt_modules", ".eggs"};
    return s;
}

bool isSqlExt(const std::string& ext) {
    static const std::set<std::string> s = {".sql", ".hql", ".ddl", ".dml", ".psql", ".pgsql", ".tsql", ".bql"};
    return s.count(toLower(ext)) != 0;
}

}  // namespace

std::vector<Graph> buildGraphs(const std::vector<SourceFile>& files, const Options& opt, RunStats& stats) {
    std::vector<Graph> pages;
    Graph lineage;
    lineage.name = "SQL lineage";
    SqlContext sqlCtx{&lineage, opt.queries};
    const bool lineagePage = opt.mode != Mode::Dag;
    const bool dagPages = opt.mode != Mode::Sql;
    const bool readPython = dagPages || useTaskSql(opt);

    for (const auto& f : files) {
        if (!f.isSql) continue;
        ++stats.sqlFiles;
        // In Dag mode the files are only used to resolve sql="file.sql" of tasks.
        if (!lineagePage) continue;
        SqlAnalysis a = analyzeSql(f.text, fileStem(f.path));
        addSqlAnalysis(sqlCtx, a, f.path, {});
    }

    DagBuilder builder(files, opt, sqlCtx);
    if (readPython) {
        for (const auto& f : files) {
            if (f.isSql) continue;
            ++stats.pyFiles;
            if (!opt.allPython && !looksLikePipelineCode(f.text)) continue;
            PyAnalysis a = analyzePython(f.text, fileStem(f.path));
            if (a.parseErrors > 0) {
                stats.warnings.push_back(f.path + ": " + std::to_string(a.parseErrors) +
                                         " statement(s) could not be parsed and were skipped");
            }
            if (a.dags.empty()) continue;
            ++stats.pipelineFiles;
            builder.addFile(f, std::move(a));
        }
        builder.resolveAssets();
        builder.analyzeTaskSql();
    }

    stats.sqlTasks = builder.sqlTaskCount();
    if (dagPages) {
        stats.dags = static_cast<int>(builder.dags.size());
        stats.tasks = builder.taskCount();
    }
    if (dagPages && !builder.dags.empty()) {
        if (opt.split) {
            for (size_t i = 0; i < builder.dags.size(); ++i) {
                pages.push_back(builder.buildPage({static_cast<int>(i)}, builder.dags[i].key));
            }
        } else {
            std::vector<int> all(builder.dags.size());
            for (size_t i = 0; i < all.size(); ++i) all[i] = static_cast<int>(i);
            pages.push_back(builder.buildPage(all, builder.dags.size() == 1 ? builder.dags[0].key : "DAGs"));
        }
    }
    if (lineagePage && !lineage.empty()) {
        classifyTables(lineage);
        groupLineage(lineage, opt.sqlGroup);
        for (auto& n : lineage.nodes()) {
            if (n.kind == NodeKind::Table || n.kind == NodeKind::View) ++stats.tables;
        }
        pages.push_back(std::move(lineage));
    } else if (!lineagePage) {
        std::set<std::string> tables;
        for (auto& p : pages) {
            for (auto& n : p.nodes()) {
                if (n.kind == NodeKind::Table || n.kind == NodeKind::View) tables.insert(n.id);
            }
        }
        stats.tables = static_cast<int>(tables.size());
    }
    for (auto& p : pages) stats.edges += static_cast<int>(p.edges().size());
    stats.pages = static_cast<int>(pages.size());
    return pages;
}

std::string renderOutput(const std::vector<Graph>& pages, const Options& opt) {
    RenderOptions ro;
    ro.leftToRight = opt.leftToRight;
    ro.legend = opt.legend;
    ro.edgeLabels = opt.edgeLabels;
    ro.generator = std::string("dag2drawio ") + kVersion;
    if (opt.format == "mermaid") return renderMermaid(pages, ro);
    if (opt.format == "json") return renderJson(pages);
    return renderDrawio(pages, ro);
}

bool collectFiles(const Options& opt, std::vector<SourceFile>& files, std::string& error, const LogFn& log) {
    const uintmax_t maxSize = 20u * 1024u * 1024u;
    // SQL files are needed for the lineage, and in Dag mode to resolve sql="file.sql" of tasks.
    const bool wantSql = opt.mode != Mode::Dag || useTaskSql(opt);
    // Python files are needed for DAGs, and in Sql mode for the SQL inside tasks.
    const bool wantPython = opt.mode != Mode::Sql || useTaskSql(opt);
    auto consider = [&](const fs::path& p, const std::string& display) {
        std::string ext = pathToUtf8(p.extension());
        bool sql = isSqlExt(ext);
        bool py = toLower(ext) == ".py";
        if (!(sql && wantSql) && !(py && wantPython)) return;
        if (excluded(opt, display)) return;
        std::error_code ec;
        auto size = fs::file_size(p, ec);
        if (ec || size > maxSize) {
            if (log) log("skipped (too large or unreadable): " + display);
            return;
        }
        SourceFile f;
        f.path = display;
        f.absPath = pathToUtf8(fs::absolute(p, ec));
        f.isSql = sql;
        if (!readTextFile(p, f.text)) {
            if (log) log("cannot read: " + display);
            return;
        }
        files.push_back(std::move(f));
    };

    for (const auto& input : opt.inputs) {
        fs::path p = pathFromUtf8(input);
        std::error_code ec;
        if (fs::is_regular_file(p, ec)) {
            consider(p, displayPath(p.filename()));
            continue;
        }
        if (!fs::is_directory(p, ec)) {
            error = "input not found: " + input;
            return false;
        }
        fs::path root = fs::weakly_canonical(fs::absolute(p, ec), ec);
        std::string rootName = pathToUtf8(root.filename());
        fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end;
        if (ec) {
            error = "cannot open folder: " + input;
            return false;
        }
        for (; it != end; it.increment(ec)) {
            if (ec) {
                ec.clear();
                continue;
            }
            const fs::path& cur = it->path();
            std::error_code ec2;
            if (it->is_directory(ec2)) {
                std::string name = pathToUtf8(cur.filename());
                if (skippedDirs().count(name) || (startsWith(name, ".") && name.size() > 1)) {
                    it.disable_recursion_pending();
                }
                continue;
            }
            if (!it->is_regular_file(ec2)) continue;
            std::string rel = displayPath(cur.lexically_relative(root));
            consider(cur, rootName.empty() ? rel : rootName + "/" + rel);
        }
    }
    std::sort(files.begin(), files.end(), [](const SourceFile& a, const SourceFile& b) { return a.path < b.path; });
    if (files.empty()) {
        if (!wantPython) error = "no .sql files found in the input";
        else if (!wantSql) error = "no .py files found in the input";
        else error = "no .sql or .py files found in the input";
        return false;
    }
    return true;
}

std::string defaultOutputPath(const Options& opt) {
    std::string ext = opt.format == "mermaid" ? ".mmd" : (opt.format == "json" ? ".json" : ".drawio");
    std::string name = "dag2drawio";
    if (opt.inputs.size() == 1) {
        std::error_code ec;
        fs::path p = fs::weakly_canonical(fs::absolute(pathFromUtf8(opt.inputs[0]), ec), ec);
        std::string n = pathToUtf8(fs::is_directory(p, ec) ? p.filename() : p.stem());
        if (!n.empty()) name = n;
    }
    return name + ext;
}

bool run(const Options& opt, RunStats& stats, std::string& error, const LogFn& log, std::string* stdoutText) {
    std::vector<SourceFile> files;
    if (!collectFiles(opt, files, error, log)) return false;
    if (log) log("files: " + std::to_string(files.size()));
    std::vector<Graph> pages = buildGraphs(files, opt, stats);
    for (auto& w : stats.warnings) {
        if (log) log("warning: " + w);
    }
    if (pages.empty()) {
        if (opt.mode == Mode::Sql) error = "nothing to draw: no SQL that reads or writes tables was found";
        else if (opt.mode == Mode::Dag) error = "nothing to draw: no DAGs were found";
        else error = "nothing to draw: no DAGs and no SQL data flow found";
        return false;
    }
    std::string text = renderOutput(pages, opt);
    std::string out = opt.output.empty() ? defaultOutputPath(opt) : opt.output;
    stats.outputPath = out;
    if (out == "-") {
        if (stdoutText) *stdoutText = std::move(text);
        return true;
    }
    return writeOutputFile(out, text, error);
}

bool writeOutputFile(const std::string& path, const std::string& text, std::string& error) {
    fs::path op = pathFromUtf8(path);
    std::error_code ec;
    if (op.has_parent_path()) fs::create_directories(op.parent_path(), ec);
    if (!writeTextFile(op, text)) {
        error = "cannot write output file: " + path;
        return false;
    }
    return true;
}

}  // namespace d2d
