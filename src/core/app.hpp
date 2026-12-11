// SPDX-License-Identifier: MIT
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "graph.hpp"

namespace d2d {

extern const char* const kVersion;

struct Options {
    std::vector<std::string> inputs;  // files or folders (UTF-8)
    std::string output;               // output file, "-" for stdout, empty for automatic
    std::string format = "drawio";    // drawio, mermaid, json
    bool sql = true;
    bool python = true;
    bool split = false;           // one page per DAG
    bool leftToRight = true;
    std::string sqlGroup = "schema";  // schema, file, none
    bool taskSql = true;          // link SQL used by tasks to tables
    bool legend = true;
    bool edgeLabels = false;
    bool queries = true;          // show SELECT-only statements
    bool allPython = false;       // parse every .py file, not only pipeline code
    std::vector<std::string> excludes;
};

struct SourceFile {
    std::string path;     // display path, relative to the input root, '/' separators
    std::string absPath;  // absolute path (UTF-8), may be empty in tests
    std::string text;
    bool isSql = false;
};

struct RunStats {
    int sqlFiles = 0;
    int pyFiles = 0;
    int pipelineFiles = 0;
    int dags = 0;
    int tasks = 0;
    int tables = 0;
    int edges = 0;
    int pages = 0;
    std::vector<std::string> warnings;
    std::string outputPath;
};

using LogFn = std::function<void(const std::string&)>;

// Builds the graphs (diagram pages) from loaded files. No file system access
// except for resolving *.sql templates referenced by tasks.
std::vector<Graph> buildGraphs(const std::vector<SourceFile>& files, const Options& opt, RunStats& stats);

// Renders the pages in the selected format.
std::string renderOutput(const std::vector<Graph>& pages, const Options& opt);

// Collects files from the inputs. Returns false and sets `error` if nothing usable was found.
bool collectFiles(const Options& opt, std::vector<SourceFile>& files, std::string& error, const LogFn& log);

// Whole pipeline: collect, analyze, render and write the output file.
// If the output is "-", the text is stored in `stdoutText` instead of a file.
bool run(const Options& opt, RunStats& stats, std::string& error, const LogFn& log,
         std::string* stdoutText = nullptr);

// Default output file name for the inputs.
std::string defaultOutputPath(const Options& opt);

}  // namespace d2d
