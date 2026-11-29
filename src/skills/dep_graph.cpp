// src/skills/dep_graph.cpp — YOU IMPLEMENT. Spec §6.2.

#include "skills/dep_graph.h"

#include <algorithm>
#include <queue>
#include <unordered_set>

bool DepGraph::add_node(const std::string& name) {
    return requires_.emplace(name, std::vector<std::string>{}).second;
}

bool DepGraph::add_edge(const std::string& from, const std::string& to) {
    auto it = requires_.find(from);

    if (it == requires_.end()) {
        return false;
    }

    // Check for an existing edge
    auto& edges = it->second;

    if (std::find(edges.begin(), edges.end(), to) != edges.end()) {
        return false;
    }

    edges.push_back(to);
    required_by_[to].push_back(from);

    return true;
}

bool DepGraph::has_node(const std::string& name) const {
    return requires_.find(name) != requires_.end();
}

std::size_t DepGraph::node_count() const noexcept {
    return requires_.size();
}

const std::vector<std::string>& DepGraph::requirements(const std::string& name) const {
    auto it = requires_.find(name);

    if (it == requires_.end()) {
        static const std::vector<std::string> kNone;
        return kNone;
    }

    return it->second;
}

bool DepGraph::order_from(const std::string& root, std::vector<std::string>* out,
                          std::string* error) const {
    if (!has_node(root)) {
        *error = "unknown: " + root;
        return false;
    }

    out->clear();

    std::unordered_map<std::string, int> color;
    std::vector<std::string> path;

    return dfs(root, color, path, out, error);
}

bool DepGraph::dfs(const std::string& node, std::unordered_map<std::string, int>& color,
                   std::vector<std::string>& path, std::vector<std::string>* out,
                   std::string* error) const {

    // 0 = white, 1 = gray, 2 = black
    color[node] = 1;
    path.push_back(node);

    auto it = requires_.find(node);

    for (const std::string& dep : it->second) {
        if (!has_node(dep)) {
            *error = "missing: " + dep + " (required by " + node + ")";
            return false;
        }

        if (color[dep] == 1) {
            auto start = std::find(path.begin(), path.end(), dep);

            *error = "cycle: " + dep;

            for (auto p = start + 1; p != path.end(); ++p) {
                *error += " -> " + *p;
            }

            *error += " -> " + dep;
            return false;
        }

        if (color[dep] == 0) {
            if (!dfs(dep, color, path, out, error)) {
                return false;
            }
        }
    }

    path.pop_back();
    color[node] = 2;
    out->push_back(node);

    return true;
}

std::vector<std::string> DepGraph::dependents(const std::string& name) const {
    std::vector<std::string> result;
    std::unordered_set<std::string> visited;
    std::queue<std::string> q;

    visited.insert(name);
    q.push(name);

    while (!q.empty()) {
        std::size_t level_size = q.size();
        std::vector<std::string> next_level;

        for (std::size_t i = 0; i < level_size; ++i) {
            std::string current = q.front();
            q.pop();

            auto it = required_by_.find(current);

            if (it == required_by_.end()) {
                continue;
            }

            for (const std::string& dependent : it->second) {
                if (visited.insert(dependent).second) {
                    next_level.push_back(dependent);
                }
            }
        }

        std::sort(next_level.begin(), next_level.end());

        for (const std::string& dependent : next_level) {
            result.push_back(dependent);
            q.push(dependent);
        }
    }

    return result;
}
