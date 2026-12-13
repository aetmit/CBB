#include "mir/cfg.hpp"

#include <sstream>
#include <type_traits>

namespace cbb {

namespace mir {

namespace {

const char *binary_operator(binarytype op) {
    switch (op) {
        case binarytype::add: return "+";
        case binarytype::sub: return "-";
        case binarytype::mul: return "*";
        case binarytype::div: return "/";
        case binarytype::equal: return "==";
        case binarytype::not_equal: return "!=";
        case binarytype::less: return "<";
        case binarytype::less_equal: return "<=";
        case binarytype::greater: return ">";
        case binarytype::greater_equal: return ">=";
        case binarytype::logical_and: return "&&";
        case binarytype::logical_or: return "||";
    }

    return "<invalid binary operator>";
}

const char *unary_operator(unarytype op) {
    switch (op) {
        case unarytype::negate: return "-";
        case unarytype::logical_not: return "!";
    }

    return "<invalid unary operator>";
}

void format_operand(std::ostream &out, const operand &operand) {
    std::visit([&](const auto &value) {
        using T = std::decay_t<decltype(value)>;

        if constexpr (std::is_same_v<T, literal>) {
            std::visit([&](const auto &literal_value) {
                using Literal = std::decay_t<decltype(literal_value)>;
                if constexpr (std::is_same_v<Literal, bool>) {
                    out << (literal_value ? "true" : "false");
                } else {
                    out << literal_value;
                }
            }, value.value);
        } else if constexpr (std::is_same_v<T, mirid>) {
            out << '%' << value.value;
        } else {
            out << "fn" << value.function.value;
        }
    }, operand.value);
}

void format_instruction(std::ostream &out, const instruction &instruction) {
    std::visit([&](const auto &value) {
        using T = std::decay_t<decltype(value)>;

        if constexpr (std::is_same_v<T, load>) {
            out << '%' << value.destination.value << " = load local"
                << value.source.value;
        } else if constexpr (std::is_same_v<T, store>) {
            out << "store local" << value.destination.value << " <- ";
            format_operand(out, value.source);
            out << " (result: ";
            format_operand(out, value.out);
            out << ')';
        } else if constexpr (std::is_same_v<T, binary>) {
            out << '%' << value.destination.value << " = ";
            format_operand(out, value.left);
            out << ' ' << binary_operator(value.op) << ' ';
            format_operand(out, value.right);
        } else if constexpr (std::is_same_v<T, call>) {
            if (value.destination) {
                out << '%' << value.destination->value << " = ";
            }
            out << "call ";
            format_operand(out, value.callee);
            out << '(';
            for (std::size_t i = 0; i < value.arguments.size(); ++i) {
                if (i != 0) {
                    out << ", ";
                }
                format_operand(out, value.arguments[i]);
            }
            out << ')';
        } else if constexpr (std::is_same_v<T, unary>) {
            out << '%' << value.destination.value << " = "
                << unary_operator(value.op);
            format_operand(out, value.value);
        }
    }, instruction.value);
}

void format_terminator(std::ostream &out, const terminator &terminator) {
    std::visit([&](const auto &value) {
        using T = std::decay_t<decltype(value)>;

        if constexpr (std::is_same_v<T, return_>) {
            out << "return";
            if (value.value) {
                out << ' ';
                format_operand(out, *value.value);
            }
        } else if constexpr (std::is_same_v<T, jmp>) {
            out << "goto bb" << value.target.value;
        } else if constexpr (std::is_same_v<T, jmp_if>) {
            out << "branch ";
            format_operand(out, value.condition);
            out << ", bb" << value.true_block.value
                << ", bb" << value.false_block.value;
        } else if constexpr (std::is_same_v<T, unreachable>) {
            out << "unreachable";
        }
    }, terminator.value);
}

void format_function(std::ostream &out, const function &function) {
    out << "  fn" << function.id.value << '(';
    for (std::size_t i = 0; i < function.params.size(); ++i) {
        if (i != 0) {
            out << ", ";
        }
        const param &param = function.params[i];
        out << "local" << param.local.value << ": " << param.type;
    }
    out << ") -> " << function.return_type;

    if (function.blocks.empty()) {
        out << ";\n";
        return;
    }

    out << " {\n";
    if (!function.locals.empty()) {
        out << "    locals:\n";
        for (std::size_t i = 0; i < function.locals.size(); ++i) {
            out << "      local" << i << ": " << function.locals[i] << '\n';
        }
    }

    for (const basic_block &block : function.blocks) {
        out << "    bb" << block.id.value << ":\n";
        for (const instruction &instruction : block.instructions) {
            out << "      ";
            format_instruction(out, instruction);
            out << '\n';
        }
        out << "      ";
        if (block.term) {
            format_terminator(out, *block.term);
        } else {
            out << "<unterminated>";
        }
        out << '\n';
    }

    out << "  }\n";
}

} // namespace

std::string cfg_formatter::format(const mod &program) {
    std::ostringstream out;
    out << "module\n";

    for (const function &function : program.functions) {
        format_function(out, function);
    }

    return out.str();
}

} // namespace mir

} // namespace cbb
