#include "minic/parsergen/parse_table.hpp"

#include "grammar.hpp"

#include <algorithm>
#include <set>
#include <sstream>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace minic {
namespace {

using parsergen::Grammar;
using parsergen::end_of_input;
using Symbols = std::set<std::string>;

struct Item {
    ProductionId production_id;
    std::size_t dot;

    bool operator<(const Item& other) const {
        return std::tie(production_id, dot) < std::tie(other.production_id, other.dot);
    }
};

using ItemSet = std::set<Item>;

struct FirstSet {
    Symbols terminals;
    bool nullable = false;
};

struct FollowSet {
    Symbols terminals;
    // For X -> ... Y . suffix, record this item if FIRST(suffix) contains else.
    // Propagation through nullable suffixes preserves the original item.
    ItemSet else_sources;
};

using FirstSets = std::map<std::string, FirstSet>;
using FollowSets = std::map<std::string, FollowSet>;

template <typename T>
bool add_all(std::set<T>& destination, const std::set<T>& source) {
    const auto before = destination.size();
    destination.insert(source.begin(), source.end());
    return destination.size() != before;
}

FirstSet first_of_suffix(const std::vector<std::string>& rhs, std::size_t begin,
                         const FirstSets& first) {
    FirstSet result;
    for (std::size_t i = begin; i < rhs.size(); ++i) {
        const auto symbol_first = first.find(rhs[i]);
        if (symbol_first == first.end()) {
            result.terminals.insert(rhs[i]);
            return result;
        }
        add_all(result.terminals, symbol_first->second.terminals);
        if (!symbol_first->second.nullable) {
            return result;
        }
    }
    result.nullable = true;
    return result;
}

FirstSets compute_first(const Grammar& grammar) {
    FirstSets first;
    for (const auto& entry : grammar.by_lhs) {
        first.emplace(entry.first, FirstSet{});
    }

    bool changed;
    do {
        changed = false;
        for (const auto& entry : grammar.productions) {
            const auto& production = entry.second;
            const auto rhs_first = first_of_suffix(production.rhs, 0, first);
            auto& lhs_first = first.at(production.lhs);
            changed |= add_all(lhs_first.terminals, rhs_first.terminals);
            if (rhs_first.nullable && !lhs_first.nullable) {
                lhs_first.nullable = true;
                changed = true;
            }
        }
    } while (changed);
    return first;
}

FollowSets compute_follow(const Grammar& grammar, const FirstSets& first) {
    FollowSets follow;
    for (const auto& entry : grammar.by_lhs) {
        follow.emplace(entry.first, FollowSet{});
    }
    follow.at(grammar.productions.at(0).lhs).terminals.emplace(end_of_input);

    bool changed;
    do {
        changed = false;
        for (const auto& entry : grammar.productions) {
            const auto& production = entry.second;
            for (std::size_t i = 0; i < production.rhs.size(); ++i) {
                auto symbol_follow = follow.find(production.rhs[i]);
                if (symbol_follow == follow.end()) {
                    continue;
                }
                auto& target = symbol_follow->second;
                const auto suffix_first = first_of_suffix(production.rhs, i + 1, first);
                changed |= add_all(target.terminals, suffix_first.terminals);
                if (suffix_first.terminals.count("else") != 0) {
                    changed |= target.else_sources.insert({production.id, i + 1}).second;
                }
                if (suffix_first.nullable && symbol_follow->first != production.lhs) {
                    const auto& parent = follow.at(production.lhs);
                    changed |= add_all(target.terminals, parent.terminals);
                    // A new source can arrive after the terminal set has stabilized.
                    changed |= add_all(target.else_sources, parent.else_sources);
                }
            }
        }
    } while (changed);
    return follow;
}

using Transitions = std::map<std::string, StateId>;

struct Automaton {
    std::vector<ItemSet> states;
    std::vector<Transitions> transitions;
};

ItemSet closure(const Grammar& grammar, ItemSet items) {
    std::vector<Item> pending(items.begin(), items.end());
    for (std::size_t i = 0; i < pending.size(); ++i) {
        const Item item = pending[i];
        const auto& rhs = grammar.productions.at(item.production_id).rhs;
        if (item.dot == rhs.size()) {
            continue;
        }
        const auto next = grammar.by_lhs.find(rhs[item.dot]);
        if (next != grammar.by_lhs.end()) {
            for (ProductionId id : next->second) {
                const Item initial{id, 0};
                if (items.insert(initial).second) {
                    pending.push_back(initial);
                }
            }
        }
    }
    return items;
}

Automaton build_lr0(const Grammar& grammar) {
    Automaton automaton;
    automaton.states.push_back(closure(grammar, {{0, 0}}));
    std::map<ItemSet, StateId> state_ids{{automaton.states.front(), 0}};

    for (StateId state = 0; state < automaton.states.size(); ++state) {
        std::map<std::string, ItemSet> kernels;
        for (const Item& item : automaton.states[state]) {
            const auto& rhs = grammar.productions.at(item.production_id).rhs;
            if (item.dot < rhs.size()) {
                kernels[rhs[item.dot]].insert({item.production_id, item.dot + 1});
            }
        }
        // Process symbols in order so repeated runs assign the same state IDs.
        Transitions transitions;
        for (auto& [symbol, kernel] : kernels) {
            ItemSet target = closure(grammar, std::move(kernel));
            const auto [entry, added] = state_ids.emplace(target, automaton.states.size());
            if (added) {
                automaton.states.push_back(std::move(target));
            }
            transitions.emplace(symbol, entry->second);
        }
        automaton.transitions.push_back(std::move(transitions));
    }
    return automaton;
}

std::optional<ProductionId> matching_else_rule(const Grammar& grammar, const FollowSets& follow,
                                               const ItemSet& items, ProductionId reduce_id) {
    const auto& shorter = grammar.productions.at(reduce_id);
    if (shorter.rhs.empty() || shorter.rhs.front() != "if" ||
        grammar.by_lhs.count("if") != 0 || grammar.by_lhs.count(shorter.rhs.back()) == 0) {
        return std::nullopt;
    }

    // Even with nested conditionals, another rule may require reducing on
    // 'else'. Only shift if the matching long rule is the sole source.
    const auto& sources = follow.at(shorter.lhs).else_sources;
    if (sources.size() != 1) {
        return std::nullopt;
    }
    const auto& item = *sources.begin();
    const auto& longer = grammar.productions.at(item.production_id);
    if (items.count(item) != 0 && longer.lhs == shorter.lhs && item.dot == shorter.rhs.size() &&
        longer.rhs.size() == item.dot + 2 && longer.rhs[item.dot] == "else" &&
        longer.rhs.back() == shorter.rhs.back() &&
        std::equal(shorter.rhs.begin(), shorter.rhs.end(), longer.rhs.begin())) {
        return longer.id;
    }
    return std::nullopt;
}

void describe_else_sources(std::ostream& message, const std::string& lhs, const ItemSet& sources) {
    if (sources.size() < 2) {
        return;
    }
    message << " FOLLOW(" << lhs << ") receives 'else' from ";
    const char* separator = "";
    for (const auto& source : sources) {
        message << separator << "production " << source.production_id
                << " (after symbol " << source.dot << ')';
        separator = ", ";
    }
    message << ';';
}

Action resolve_action(const Grammar& grammar, const FollowSets& follow, const ItemSet& items,
                      StateId state, const std::string& lookahead,
                      const std::vector<Action>& choices,
                      std::vector<ResolvedConflict>& resolved_conflicts) {
    if (choices.size() == 1) {
        return choices.front();
    }
    if (choices.size() == 2 && lookahead == "else") {
        const auto shift_first = std::holds_alternative<Shift>(choices.front());
        const auto* shift = std::get_if<Shift>(&choices[shift_first ? 0 : 1]);
        const auto* reduce = std::get_if<Reduce>(&choices[shift_first ? 1 : 0]);
        if (shift && reduce) {
            const auto else_rule = matching_else_rule(grammar, follow, items, reduce->production_id);
            if (else_rule) {
                resolved_conflicts.push_back(
                    {state, lookahead, shift->target_state, *else_rule, reduce->production_id});
                return *shift;
            }
        }
    }

    std::ostringstream message;
    message << "SLR conflict in state " << state << " on '" << lookahead << "':";
    for (const auto& choice : choices) {
        if (const auto* shift = std::get_if<Shift>(&choice)) {
            message << " shift to state " << shift->target_state << ';';
        } else if (const auto* reduce = std::get_if<Reduce>(&choice)) {
            message << " reduce by production " << reduce->production_id << ';';
            if (lookahead == "else") {
                const auto& lhs = grammar.productions.at(reduce->production_id).lhs;
                describe_else_sources(message, lhs, follow.at(lhs).else_sources);
            }
        } else {
            message << " accept;";
        }
    }
    throw std::runtime_error(message.str());
}

}  // namespace

StateId ParseTable::start_state() const noexcept {
    return 0;
}

std::optional<Action> ParseTable::action(StateId state, std::string_view kind) const {
    const auto& actions = rows_.at(state).actions;
    const auto entry = actions.find(kind);
    if (entry == actions.end()) {
        return std::nullopt;
    }
    return entry->second;
}

std::optional<StateId> ParseTable::go_to(StateId state, std::string_view lhs) const {
    const auto& gotos = rows_.at(state).gotos;
    const auto entry = gotos.find(lhs);
    if (entry == gotos.end()) {
        return std::nullopt;
    }
    return entry->second;
}

const Production& ParseTable::production(ProductionId id) const {
    return productions_.at(id);
}

const std::vector<ResolvedConflict>& ParseTable::resolved_conflicts() const noexcept {
    return resolved_conflicts_;
}

ParseTable generate_table(std::string_view text) {
    auto grammar = parsergen::read_grammar(text);
    const auto first = compute_first(grammar);
    const auto follow = compute_follow(grammar, first);
    const auto automaton = build_lr0(grammar);

    ParseTable table;
    table.rows_.resize(automaton.states.size());
    for (StateId state = 0; state < automaton.states.size(); ++state) {
        auto& row = table.rows_[state];
        std::map<std::string, std::vector<Action>> candidates;
        for (const auto& [symbol, target] : automaton.transitions[state]) {
            if (grammar.by_lhs.count(symbol) == 0) {
                candidates[symbol].push_back(Shift{target});
            } else {
                row.gotos.emplace(symbol, target);
            }
        }
        for (const Item& item : automaton.states[state]) {
            const auto& production = grammar.productions.at(item.production_id);
            if (item.dot != production.rhs.size()) {
                continue;
            }
            if (production.id == 0) {
                candidates[std::string(end_of_input)].push_back(Accept{});
            } else {
                for (const auto& terminal : follow.at(production.lhs).terminals) {
                    candidates[terminal].push_back(Reduce{production.id});
                }
            }
        }
        // Resolve each entry only once, after collecting all possible actions.
        for (const auto& [terminal, choices] : candidates) {
            row.actions.emplace(terminal, resolve_action(grammar, follow, automaton.states[state],
                                                         state, terminal, choices,
                                                         table.resolved_conflicts_));
        }
    }
    table.productions_ = std::move(grammar.productions);
    return table;
}

}  // namespace minic
