#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace minic {

using StateId = std::size_t;
using ProductionId = std::size_t;

struct Shift {
    StateId target_state;
};

struct Reduce {
    ProductionId production_id;
};

struct Accept {};

using Action = std::variant<Shift, Reduce, Accept>;

struct Production {
    ProductionId id;
    std::string lhs;
    std::vector<std::string> rhs;
};

struct ResolvedConflict {
    StateId state;
    std::string lookahead;
    StateId target_state;
    ProductionId shift_production_id;
    ProductionId reduce_production_id;
};

class ParseTable {
public:
    StateId start_state() const noexcept;
    std::optional<Action> action(StateId state, std::string_view kind) const;
    std::optional<StateId> go_to(StateId state, std::string_view lhs) const;
    const Production& production(ProductionId id) const;
    const std::vector<ResolvedConflict>& resolved_conflicts() const noexcept;

private:
    struct Row {
        std::map<std::string, Action, std::less<>> actions;
        std::map<std::string, StateId, std::less<>> gotos;
    };

    ParseTable() = default;

    std::map<ProductionId, Production> productions_;
    std::vector<Row> rows_;
    std::vector<ResolvedConflict> resolved_conflicts_;

    friend ParseTable generate_table(std::string_view grammar);
};

ParseTable generate_table(std::string_view grammar);

}  // namespace minic
