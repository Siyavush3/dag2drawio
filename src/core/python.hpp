// SPDX-License-Identifier: MIT
#pragma once

#include <string>
#include <vector>

namespace d2d {

struct PyTask {
    std::string id;     // id inside the DAG, with task group prefix ("group.task")
    std::string label;  // task_id
    std::string op;     // operator class or decorator (@task.bash)
    std::string group;  // id of the task group, empty for top level
    std::string variant;
    bool mapped = false;
    int line = 0;
    std::string doc;
    std::vector<std::string> sqlTexts;  // inline SQL from sql=/query= arguments
    std::vector<std::string> sqlFiles;  // *.sql templates from sql=/query= arguments
    std::vector<std::string> inlets, outlets;
    std::string externalDag, externalTask, triggerDag;
};

struct PyGroup {
    std::string id;
    std::string label;
    std::string parent;
    int line = 0;
};

struct PyDag {
    std::string id;
    std::string kind;  // Airflow DAG, Prefect flow, Dagster job, Dagster assets ...
    int line = 0;
    std::string schedule;
    std::string description;
    std::vector<std::string> tags;
    std::vector<std::string> scheduleDatasets;
    std::vector<std::string> templateSearchPath;
    std::vector<PyTask> tasks;
    std::vector<PyGroup> groups;
    bool synthetic = false;  // tasks found outside any DAG
};

struct PyRef {
    int dag = -1;
    std::string id;
    bool operator==(const PyRef& o) const { return dag == o.dag && id == o.id; }
    bool operator<(const PyRef& o) const { return dag != o.dag ? dag < o.dag : id < o.id; }
};

struct PyDep {
    PyRef from, to;
};

struct PyAnalysis {
    std::vector<PyDag> dags;
    std::vector<PyDep> deps;
    // Dagster-style assets that depend on other assets by name: (asset, upstream name).
    std::vector<std::pair<PyRef, std::string>> assetDeps;
    int parseErrors = 0;
};

// Finds DAGs, tasks and their dependencies in Python source code.
// Supports Airflow (classic operators, TaskFlow API, task groups, dynamic mapping,
// chain/cross_downstream, datasets), Prefect flows and Dagster jobs/assets.
// The code is never executed: it is parsed and evaluated symbolically.
PyAnalysis analyzePython(const std::string& source, const std::string& fileStem);

// Cheap check if a Python file is worth parsing.
bool looksLikePipelineCode(const std::string& source);

}  // namespace d2d
