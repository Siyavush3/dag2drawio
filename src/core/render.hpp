// SPDX-License-Identifier: MIT
#pragma once

#include <string>
#include <vector>

#include "graph.hpp"
#include "layout.hpp"

namespace d2d {

struct RenderOptions {
    bool leftToRight = true;
    bool legend = true;
    bool edgeLabels = false;
    std::string generator = "dag2drawio";
};

// draw.io / diagrams.net file with one diagram page per graph.
std::string renderDrawio(const std::vector<Graph>& pages, const RenderOptions& opt);
// Mermaid flowchart (one block per page, separated by comments).
std::string renderMermaid(const std::vector<Graph>& pages, const RenderOptions& opt);
// Machine readable graph.
std::string renderJson(const std::vector<Graph>& pages);

}  // namespace d2d
