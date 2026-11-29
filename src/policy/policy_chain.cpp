// src/policy/policy_chain.cpp — YOU IMPLEMENT. Spec §5.3.

#include "policy/policy_chain.h"

#include <utility>

bool PolicyChain::add(std::unique_ptr<Policy> child) {
    if (child == nullptr) {
        return false;
    }

    children_.push_back(std::move(child));
    return true;
}

std::size_t PolicyChain::size() const noexcept { return children_.size(); }

Decision PolicyChain::evaluate(const CommandRequest& req) {
    if (children_.empty()) {
        return Decision::deny("Empty policy chain", name());
    }

    bool hasAsk = false;
    Decision firstAsk;

    for (const auto& child : children_) {
        Decision result = child->evaluate(req);

        // Deny takes priority over everything else
        if (result.kind == Decision::Kind::Deny) {
            return result;
        }

        // Save the first Ask decision
        if (result.kind == Decision::Kind::Ask && !hasAsk) {
            firstAsk = result;
            hasAsk = true;
        }
    }

    if (hasAsk) {
        return firstAsk;
    }

    return Decision::allow("All policies allowed", name());
}
