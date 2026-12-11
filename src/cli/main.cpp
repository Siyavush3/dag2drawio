// SPDX-License-Identifier: MIT
// dag2drawio command line tool.
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "app.hpp"
#include "util.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace {

const char* kUsage = R"(dag2drawio - document SQL and Python DAG code as draw.io diagrams.
Works offline. Nothing is executed and nothing is sent anywhere.

Usage:
  dag2drawio [options] <path>...

<path> is a folder (scanned recursively) or a .sql / .py file.

Output:
  -o, --output FILE        output file ("-" for stdout). Default: <input-name>.drawio
  -f, --format FORMAT      drawio (default), mermaid or json

What to document:
  -m, --mode MODE          all (default): DAGs and SQL lineage
                           sql: only SQL lineage (*.sql files and the SQL
                                inside DAG tasks), no DAGs
                           dag: only DAG structure, no tables
      --sql-only           same as --mode sql
      --dag-only           same as --mode dag (--python-only also works)
      --task-sql           use the SQL of tasks (sql=, query=, *.sql templates).
                           With --mode dag: show the tables each task reads and writes
      --no-task-sql        ignore the SQL of tasks
      --all-python         parse every .py file, not only files that mention
                           airflow, prefect, dagster, DAG( or @task
  -x, --exclude PATTERN    skip files whose path matches (substring or * ? glob),
                           can be repeated
      --no-queries         do not show SELECT statements that write nothing
      --keep-temp-tables   show technical copies (x_tmp, x_tmp_local, x_local ...)
                           as separate tables. By default they are shown as x

Diagram:
  -d, --direction DIR      LR (left to right, default) or TB (top to bottom)
      --split              one page per DAG (default: all DAGs on one page)
      --no-flow            no "Data flow" page (each DAG as one block between
                           the tables, Kafka topics and S3 it reads and writes)
      --group-sql MODE     group tables by schema (default), file or none
      --edge-labels        show statement types (INSERT, MERGE...) on SQL edges
      --no-legend          do not add a legend

Other:
  -q, --quiet              print only errors
  -v, --version            print the version
  -h, --help               print this help

Examples:
  dag2drawio ./airflow/dags
  dag2drawio --split -o docs/pipelines.drawio dags/ sql/
  dag2drawio --sql-only --group-sql file -d TB warehouse/
  dag2drawio --dag-only --split dags/
)";

#ifdef _WIN32
std::vector<std::string> utf8Args() {
    std::vector<std::string> out;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return out;
    for (int i = 0; i < argc; ++i) {
        int len = WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, nullptr, 0, nullptr, nullptr);
        std::string s(len > 0 ? static_cast<size_t>(len - 1) : 0, '\0');
        if (len > 1) WideCharToMultiByte(CP_UTF8, 0, argv[i], -1, &s[0], len, nullptr, nullptr);
        out.push_back(s);
    }
    LocalFree(argv);
    return out;
}
#endif

int fail(const std::string& msg) {
    std::cerr << "dag2drawio: " << msg << "\n";
    std::cerr << "Try 'dag2drawio --help'.\n";
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    std::vector<std::string> args = utf8Args();
    if (args.empty()) {
        for (int i = 0; i < argc; ++i) args.emplace_back(argv[i]);
    }
#else
    std::vector<std::string> args(argv, argv + argc);
#endif
    d2d::Options opt;
    bool quiet = false;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto value = [&](std::string& out) -> bool {
            if (i + 1 >= args.size()) return false;
            out = args[++i];
            return true;
        };
        std::string v;
        if (a == "-h" || a == "--help" || a == "/?") {
            std::cout << kUsage;
            return 0;
        } else if (a == "-v" || a == "--version") {
            std::cout << "dag2drawio " << d2d::kVersion << "\n";
            return 0;
        } else if (a == "-o" || a == "--output") {
            if (!value(opt.output)) return fail("missing value for " + a);
        } else if (a == "-f" || a == "--format") {
            if (!value(v)) return fail("missing value for " + a);
            v = d2d::toLower(v);
            if (v == "mmd") v = "mermaid";
            if (v != "drawio" && v != "mermaid" && v != "json") return fail("unknown format: " + v);
            opt.format = v;
        } else if (a == "-d" || a == "--direction") {
            if (!value(v)) return fail("missing value for " + a);
            v = d2d::toUpper(v);
            if (v != "LR" && v != "TB" && v != "TD") return fail("direction must be LR or TB");
            opt.leftToRight = v == "LR";
        } else if (a == "--group-sql") {
            if (!value(v)) return fail("missing value for " + a);
            v = d2d::toLower(v);
            if (v != "schema" && v != "file" && v != "none") return fail("--group-sql must be schema, file or none");
            opt.sqlGroup = v;
        } else if (a == "-x" || a == "--exclude") {
            if (!value(v)) return fail("missing value for " + a);
            opt.excludes.push_back(v);
        } else if (a == "-m" || a == "--mode") {
            if (!value(v)) return fail("missing value for " + a);
            if (!d2d::parseMode(v, opt.mode)) return fail("--mode must be all, sql or dag");
        } else if (a == "--sql-only") {
            opt.mode = d2d::Mode::Sql;
        } else if (a == "--dag-only" || a == "--python-only") {
            opt.mode = d2d::Mode::Dag;
        } else if (a == "--all-python") {
            opt.allPython = true;
        } else if (a == "--task-sql") {
            opt.taskSql = 1;
        } else if (a == "--no-task-sql") {
            opt.taskSql = 0;
        } else if (a == "--no-queries") {
            opt.queries = false;
        } else if (a == "--split") {
            opt.split = true;
        } else if (a == "--no-flow") {
            opt.flow = false;
        } else if (a == "--keep-temp-tables") {
            opt.mergeTechTables = false;
        } else if (a == "--edge-labels") {
            opt.edgeLabels = true;
        } else if (a == "--no-legend") {
            opt.legend = false;
        } else if (a == "-q" || a == "--quiet") {
            quiet = true;
        } else if (a.size() > 1 && a[0] == '-' && a != "-") {
            return fail("unknown option: " + a);
        } else {
            opt.inputs.push_back(a);
        }
    }
    if (opt.inputs.empty()) {
        std::cout << kUsage;
        return 2;
    }

    d2d::RunStats stats;
    std::string error, text;
    auto log = [&](const std::string& msg) {
        if (!quiet) std::cerr << msg << "\n";
    };
    if (!d2d::run(opt, stats, error, log, &text)) {
        std::cerr << "dag2drawio: " << error << "\n";
        return 1;
    }
    if (stats.outputPath == "-") {
        std::cout << text;
        return 0;
    }
    if (!quiet) {
        std::cerr << "mode: " << d2d::modeName(opt.mode) << "\n";
        std::cerr << "SQL files: " << stats.sqlFiles << ", Python files: " << stats.pyFiles
                  << " (with pipelines: " << stats.pipelineFiles << ")\n";
        if (opt.mode != d2d::Mode::Sql) std::cerr << "DAGs: " << stats.dags << ", tasks: " << stats.tasks << ", ";
        if (opt.mode == d2d::Mode::Sql && stats.sqlTasks > 0) std::cerr << "tasks with SQL: " << stats.sqlTasks << ", ";
        std::cerr << "tables: " << stats.tables << ", links: " << stats.edges << ", pages: " << stats.pages << "\n";
        std::cerr << "Written: " << stats.outputPath << "\n";
    }
    return 0;
}
