// src/skills/skill_index.cpp — YOU IMPLEMENT. Spec §6.3.

#include "skills/skill_index.h"
#include "util/min_heap.h"
#include "util/text.h"

#include <utility>

void SkillIndex::add(std::size_t doc_id, std::string_view text) {
    // Get the unique words from the document
    auto words = unique_tokens(text);

    for (const auto& word : words) {
        postings_[word].push_back(doc_id);
    }
}

const std::vector<std::size_t>* SkillIndex::postings(std::string_view word) const {
    auto it = postings_.find(std::string(word));

    if (it == postings_.end()) {
        return nullptr;
    }

    return &it->second;
}

std::size_t SkillIndex::word_count() const noexcept {
    return postings_.size();
}

std::vector<std::size_t> SkillIndex::search(std::string_view query, std::size_t k) const {
    if (k == 0) {
        return {};
    }

    // Count the number of matching words for each document
    std::unordered_map<std::size_t, std::size_t> score;

    auto words = unique_tokens(query);

    for (const auto& word : words) {
        auto it = postings_.find(word);

        if (it == postings_.end()) {
            continue;
        }

        for (std::size_t doc_id : it->second) {
            ++score[doc_id];
        }
    }

    // Store each document's score and ID
    std::vector<std::pair<std::size_t, std::size_t>> hits;

    for (const auto& entry : score) {
        hits.push_back({entry.second, entry.first});
    }

    // Lower scores are worse. Larger IDs lose ties.
    auto worse = [](const auto& a, const auto& b) {
        if (a.first != b.first) {
            return a.first < b.first;
        }

        return a.second > b.second;
    };

    auto best = top_k(hits, k, worse);

    std::vector<std::size_t> result;

    for (const auto& entry : best) {
        result.push_back(entry.second);
    }

    return result;
}
