#include "minic/parsergen/parse_table.hpp"

#include <algorithm>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {

using namespace minic;

void require(bool condition, std::string_view description) {
    if (!condition) {
        throw std::runtime_error(std::string(description));
    }
}

StateId shift_target(const std::optional<Action>& action) {
    require(action && std::holds_alternative<Shift>(*action), "expected a shift");
    return std::get<Shift>(*action).target_state;
}

bool reduces_by(const std::optional<Action>& action, ProductionId id) {
    if (!action) {
        return false;
    }
    const auto* reduce = std::get_if<Reduce>(&*action);
    return reduce && reduce->production_id == id;
}

struct Trace {
    bool accepted = false;
    std::size_t cursor = 0;
    std::vector<ProductionId> reductions;
};

// Exercise B's public table with hand-written Token kinds, without needing A or C.
Trace trace_table(const ParseTable& table, const std::vector<std::string_view>& kinds) {
    Trace trace;
    std::vector<StateId> states{table.start_state()};
    while (trace.cursor < kinds.size()) {
        const auto action = table.action(states.back(), kinds[trace.cursor]);
        if (!action) {
            return trace;
        }
        if (const auto* shift = std::get_if<Shift>(&*action)) {
            states.push_back(shift->target_state);
            ++trace.cursor;
        } else if (const auto* reduce = std::get_if<Reduce>(&*action)) {
            const auto& production = table.production(reduce->production_id);
            require(production.rhs.size() < states.size(), "reduction underflowed the state stack");
            states.resize(states.size() - production.rhs.size());
            const auto next = table.go_to(states.back(), production.lhs);
            require(next.has_value(), "missing GOTO after reduction");
            states.push_back(*next);
            trace.reductions.push_back(production.id);
        } else {
            require(kinds[trace.cursor] == "EOF" && trace.cursor + 1 == kinds.size(),
                    "input was accepted before its final EOF");
            trace.accepted = true;
            return trace;
        }
    }
    throw std::runtime_error("test input was consumed without accepting on EOF");
}

void test_regeneration() {
    const auto ident = generate_table(std::string("\xEF\xBB\xBF%start S\r\n42 S -> IDENT\r\n"));
    const auto number = generate_table("%start S\n42 S -> NUMBER\n");
    const auto state = shift_target(ident.action(ident.start_state(), "IDENT"));
    require(!ident.action(ident.start_state(), "NUMBER"), "IDENT grammar shifted NUMBER");
    require(reduces_by(ident.action(state, "EOF"), 42), "lost the explicit production ID");
    require(ident.production(42).rhs == std::vector<std::string>{"IDENT"},
            "table did not retain the grammar after the input string was destroyed");
    require(ident.production(0).rhs == std::vector<std::string>{"S"}, "bad augmented rule");

    shift_target(number.action(number.start_state(), "NUMBER"));
    require(!number.action(number.start_state(), "IDENT"), "regenerated table still shifts IDENT");
    require(trace_table(ident, {"IDENT", "EOF"}).accepted, "IDENT input should be accepted");
    require(trace_table(number, {"NUMBER", "EOF"}).accepted, "NUMBER input should be accepted");

    const auto collision = generate_table("%start S\n1 S -> S'\n");
    require(collision.production(0).lhs != "S'", "augmented rule reused a terminal name");
    require(trace_table(collision, {"S'", "EOF"}).accepted, "terminal named S' was lost");
}

void test_follow_through_nullable_suffix() {
    const auto table = generate_table(
        "%start S\n"
        "1 S -> Prefix Middle Suffix\n"
        "2 Prefix -> %empty\n"
        "3 Middle -> B\n"
        "4 B -> %empty\n"
        "5 B -> x\n"
        "6 Suffix -> y\n"
        "7 Suffix -> %empty\n");

    for (std::string_view lookahead : {"x", "y", "EOF"}) {
        require(reduces_by(table.action(table.start_state(), lookahead), 2),
                "FOLLOW(Prefix) missed a symbol from a nullable suffix");
    }
    require(!table.action(table.start_state(), "z"), "unexpected lookahead acquired an action");
    require(table.production(2).rhs.empty(), "%empty must produce an empty RHS");
    require(trace_table(table, {"EOF"}).accepted, "nullable grammar rejected an empty program");
    require(trace_table(table, {"x", "y", "EOF"}).accepted, "grammar rejected nonempty suffixes");
}

void expect_generation_error(std::string_view grammar,
                             std::initializer_list<std::string_view> expected) {
    try {
        generate_table(grammar);
    } catch (const std::runtime_error& error) {
        const std::string_view message(error.what());
        for (const auto fragment : expected) {
            require(message.find(fragment) != std::string_view::npos,
                    "unexpected generation error: " + std::string(message));
        }
        return;
    }
    throw std::runtime_error("expected grammar generation to fail");
}

void test_diagnostics() {
    expect_generation_error("%start S\n1 S -> x\n1 S -> y\n",
                            {"line 3", "duplicate production ID 1"});
    expect_generation_error("%start S\n1 S -> EOF\n", {"line 2", "reserved symbol 'EOF'"});
    expect_generation_error("%start Missing\n1 S -> x\n", {"line 1", "no productions"});
    expect_generation_error("%start S\n1 S -> E\n2 E -> E + E\n3 E -> IDENT\n",
                            {"SLR conflict in state", "'+'", "shift", "production 2"});
    expect_generation_error("%start S\n1 S -> A\n2 S -> B\n3 A -> x\n4 B -> x\n",
                            {"SLR conflict in state", "'EOF'", "production 3", "production 4"});
    expect_generation_error("%start S\n1 S -> A else IDENT\n2 A -> IDENT\n3 A -> IDENT else IDENT\n",
                            {"SLR conflict in state", "'else'", "shift", "production 2"});
}

void test_else_conflict_boundary() {
    // In "if x else end", only S can own the else. Shifting it into T loses this input.
    const std::string outer_else =
        "%start S\n"
        "1 S -> T else end\n"
        "2 T -> if A\n"
        "3 T -> if A else A\n"
        "4 A -> x\n";
    expect_generation_error(outer_else, {"SLR conflict in state", "'else'", "shift", "production 2"});

    // Issue #9: "if x else end" needs a reduction, "if x else x else end" needs a shift.
    // Both choices see the same prefix and lookahead, even though A can now nest T.
    expect_generation_error(outer_else + "5 A -> T\n",
                            {"SLR conflict in state", "'else'", "shift", "reduce by production 2",
                             "FOLLOW(T)", "production 1 (after symbol 1)",
                             "production 3 (after symbol 2)"});

    // Braces close an inner T before the outer else can be reached.
    expect_generation_error(outer_else + "5 A -> { T }\n6 A -> wrap A\n",
                            {"SLR conflict in state", "'else'", "shift", "production 2"});

    // The name of a nonterminal does not make it the keyword 'if'.
    expect_generation_error("%start S\n1 S -> if S\n2 S -> if S else S\n3 S -> x\n4 if -> p\n",
                            {"SLR conflict in state", "'else'", "shift", "production 1"});

    // A nullable suffix leaves the inner T exposed to the outer else.
    const auto table = generate_table(
        "%start T\n"
        "2 T -> if A\n"
        "3 T -> if A else A\n"
        "4 A -> x\n"
        "5 A -> wrap T Tail\n"
        "6 Tail -> %empty\n");
    const auto nested = trace_table(table, {"if", "wrap", "if", "x", "else", "x", "EOF"});
    require(nested.accepted && nested.reductions == std::vector<ProductionId>{4, 4, 3, 6, 5, 2},
            "else should attach to the inner if through a nullable suffix");
}

void test_else_follow_sources() {
    // FIRST(Suffix) supplies another else. With this rule order the new source
    // reaches A after the terminals stabilize, then passes through the nullable Tail to T.
    expect_generation_error(
        "%start S\n"
        "1 S -> Outer Suffix\n"
        "2 T -> if A\n"
        "3 T -> if A else A\n"
        "4 A -> x\n"
        "5 A -> T Tail\n"
        "6 Wrap -> A\n"
        "7 Outer -> Wrap\n"
        "8 Tail -> %empty\n"
        "9 Suffix -> else end\n",
        {"SLR conflict in state", "'else'", "shift", "reduce by production 2",
         "FOLLOW(T)", "production 1", "production 3"});

    // An else in FOLLOW(Other) must not prevent nearest-if binding in T.
    const auto table = generate_table(
        "%start S\n"
        "1 S -> T\n"
        "2 T -> if A\n"
        "3 T -> if A else A\n"
        "4 A -> x\n"
        "5 A -> T\n"
        "6 S -> Other else end\n"
        "7 Other -> y\n");
    require(trace_table(table, {"y", "else", "end", "EOF"}).accepted,
            "unrelated use of else should remain valid");
    const auto nested = trace_table(table, {"if", "if", "if", "x", "else", "x", "else", "x", "EOF"});
    const std::vector<ProductionId> expected{4, 4, 3, 5, 4, 3, 5, 2, 1};
    require(nested.accepted && nested.reductions == expected,
            "both else tokens should attach to the nearest available if");
}

ParseTable read_minic_table() {
    std::ifstream file("minic.grammar", std::ios::binary);
    require(file.is_open(), "could not open minic.grammar");
    const std::string grammar{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    return generate_table(grammar);
}

void test_minic() {
    const auto table = read_minic_table();
    for (ProductionId id = 1; id <= 37; ++id) {
        require(table.production(id).id == id, "missing mini-C appendix ID");
    }
    require(trace_table(table, {"EOF"}).accepted, "mini-C rejected an empty program");

    const auto handoff = trace_table(table, {"int", "IDENT", "=", "NUMBER", "-", "NUMBER", ";",
                                            "write", "(", "IDENT", ")", ";", "EOF"});
    require(handoff.accepted, "table rejected the agreed handoff program");
    const auto& reductions = handoff.reductions;
    const auto subtraction = std::find(reductions.begin(), reductions.end(), 30);
    const auto declaration = std::find(reductions.begin(), reductions.end(), 13);
    const auto write = std::find(reductions.begin(), reductions.end(), 20);
    require(subtraction < declaration && declaration < write && write != reductions.end(),
            "the handoff program did not reduce by 30, 13 and 20 in that order");

    const auto precedence = trace_table(table, {"write", "(", "NUMBER", "-", "NUMBER", "-",
                                                "NUMBER", "*", "NUMBER", ")", ";", "EOF"});
    require(precedence.accepted, "table rejected the arithmetic precedence input");
    std::vector<ProductionId> arithmetic;
    for (const auto id : precedence.reductions) {
        if (id == 30 || id == 32) {
            arithmetic.push_back(id);
        }
    }
    require(arithmetic == std::vector<ProductionId>{30, 32, 30},
            "subtraction should associate left and multiplication should bind tighter");

    const auto missing_semicolon = trace_table(table, {"int", "IDENT", "=", "NUMBER", "EOF"});
    require(!missing_semicolon.accepted && missing_semicolon.cursor == 4,
            "missing semicolon should fail on EOF");
    const auto chained_comparison = trace_table(table, {"write", "(", "NUMBER", "<", "NUMBER",
                                                        "<", "NUMBER", ")", ";", "EOF"});
    require(!chained_comparison.accepted && chained_comparison.cursor == 5,
            "chained comparisons should fail on the second operator");
}

void test_dangling_else() {
    const auto table = read_minic_table();
    const auto& conflicts = table.resolved_conflicts();
    require(conflicts.size() == 1, "expected one documented dangling else conflict");
    const auto& conflict = conflicts.front();
    require(conflict.lookahead == "else" && conflict.shift_production_id == 17 &&
                conflict.reduce_production_id == 16 &&
                shift_target(table.action(conflict.state, "else")) == conflict.target_state,
            "the documented conflict must shift else in preference to reducing rule 16");

    const auto nested = trace_table(table, {"if", "(", "IDENT", ")", "if", "(", "IDENT", ")",
                                            "write", "(", "IDENT", ")", ";", "else",
                                            "write", "(", "IDENT", ")", ";", "EOF"});
    require(nested.accepted, "table rejected nested if/else");
    std::vector<ProductionId> if_rules;
    for (const auto id : nested.reductions) {
        if (id == 16 || id == 17) {
            if_rules.push_back(id);
        }
    }
    require(if_rules == std::vector<ProductionId>{17, 16}, "else should attach to the inner if");
    std::cout << "Dangling else: state " << conflict.state << " shifts to " << conflict.target_state
              << " for production " << conflict.shift_production_id << " instead of reducing "
              << conflict.reduce_production_id << '\n';
}

}  // namespace

int main() {
    try {
        test_regeneration();
        test_follow_through_nullable_suffix();
        test_diagnostics();
        test_else_conflict_boundary();
        test_else_follow_sources();
        test_minic();
        test_dangling_else();
        std::cout << "All parser table checks passed.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
