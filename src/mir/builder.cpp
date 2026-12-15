#include "mir/builder.hpp"

#include <unordered_map>
#include <utility>
#include <vector>

#include "core/overloaded.hpp"
#include "core/error.hpp"

namespace cbb {

namespace mir {

namespace {

class function_builder {
public:
    explicit function_builder(const sema::function &source): source_(source), current_(0), next_mirid_(0) {}

    function build() {
        std::vector<param> params;

        for (const sema::param &param : source_.params) {
            const localid local = ensure_local(param.local_id, param.type);
            params.emplace_back(local, param.type);
        }

        if (source_.body) {
            collect_locals(source_.body->body);
            blocks_.emplace_back(blockid(0), std::vector<instruction>(), std::nullopt);
            current_ = blockid(0);
            emit_block(source_.body->body);

            if (!terminated()) {
                terminate(terminator(unreachable()));
            }
        }

        return function(
            functionid(source_.id),
            source_.return_type,
            std::move(params),
            std::move(locals_),
            std::move(blocks_)
        );
    }

private:
    localid ensure_local(sema::localid source, core::type type) {
        const auto found = local_map_.find(source);
        if (found != local_map_.end()) {
            return found->second;
        }

        const localid local(locals_.size());
        local_map_.emplace(source, local);
        locals_.push_back(type);
        return local;
    }

    void collect_locals(const sema::block &block) {
        for (const sema::stmt *stmt : block.body) {
            std::visit(core::overloaded {
                [&](const sema::exprstmt &) {},
                [&](const sema::var_decl &decl) {
                    ensure_local(decl.id, decl.type.type);
                },
                [&](const sema::block &nested) {
                    collect_locals(nested);
                },
                [&](const sema::return_stmt &) {},
                [&](const sema::if_stmt &if_stmt) {
                    collect_stmt_locals(if_stmt.body);
                    if (if_stmt.else_clause) {
                        collect_stmt_locals(if_stmt.else_clause);
                    }
                },
                [&](const sema::while_loop &loop) {
                    collect_stmt_locals(loop.body);
                },
                [&](const sema::break_stmt &) {},
                [&](const sema::continue_stmt &) {},
            }, stmt->value);
        }
    }

    void collect_stmt_locals(const sema::stmt *stmt) {
        std::visit(core::overloaded {
            [&](const sema::exprstmt &) {},
            [&](const sema::var_decl &decl) {
                ensure_local(decl.id, decl.type.type);
            },
            [&](const sema::block &block) {
                collect_locals(block);
            },
            [&](const sema::return_stmt &) {},
            [&](const sema::if_stmt &if_stmt) {
                collect_stmt_locals(if_stmt.body);
                if (if_stmt.else_clause) {
                    collect_stmt_locals(if_stmt.else_clause);
                }
            },
            [&](const sema::while_loop &loop) {
                collect_stmt_locals(loop.body);
            },
            [&](const sema::break_stmt &) {},
            [&](const sema::continue_stmt &) {},
        }, stmt->value);
    }

    blockid append_block() {
        const blockid id(blocks_.size());
        blocks_.emplace_back(id, std::vector<instruction>{}, std::nullopt);
        return id;
    }

    basic_block &current_block() {
        return blocks_.at(current_.value);
    }

    bool terminated() const {
        return blocks_.at(current_.value).term.has_value();
    }

    void emit(instruction instruction) {
        if (terminated()) {
            FATAL("cannot emit an instruction after a terminator");
        }
        current_block().instructions.push_back(std::move(instruction));
    }

    void terminate(terminator term) {
        if (terminated()) {
            FATAL("basic block already has a terminator");
        }
        current_block().term.emplace(std::move(term));
    }

    mirid next_mirid() {
        return next_mirid_++;
    }

    void emit_block(const sema::block &block) {
        for (const sema::stmt *stmt : block.body) {
            if (terminated()) {
                break;
            }
            emit_stmt(*stmt);
        }
    }

    void emit_stmt(const sema::stmt &stmt) {
        if (terminated()) {
            return;
        }

        std::visit(core::overloaded {
            [&](const sema::exprstmt &exprstmt) {
                (void)emit_expr(*exprstmt.expr);
            },
            [&](const sema::var_decl &decl) {
                if (decl.initaliser) {
                    const operand value = emit_expr(*decl.initaliser);
                    emit(instruction(store(
                        local_map_.at(decl.id),
                        value,
                        value
                    )));
                }
            },
            [&](const sema::block &block) {
                emit_block(block);
            },
            [&](const sema::return_stmt &return_stmt) {
                std::optional<operand> value;
                if (return_stmt.value) {
                    value.emplace(emit_expr(**return_stmt.value));
                }
                terminate(terminator(return_(std::move(value))));
            },
            [&](const sema::if_stmt &if_stmt) {
                emit_if(if_stmt);
            },
            [&](const sema::while_loop &loop) {
                emit_while(loop);
            },
            [&](const sema::break_stmt &) {
                if (loop_targets_.empty()) {
                    FATAL("'break' reached MIR lowering outside a loop");
                }
                terminate(terminator(jmp(loop_targets_.back().first)));
            },
            [&](const sema::continue_stmt &) {
                if (loop_targets_.empty()) {
                    FATAL("'continue' reached MIR lowering outside a loop");
                }
                terminate(terminator(jmp(loop_targets_.back().second)));
            },
        }, stmt.value);
    }

    void emit_if(const sema::if_stmt &if_stmt) {
        const operand condition = emit_expr(*if_stmt.condition);
        const blockid then_id = append_block();
        const bool has_else = if_stmt.else_clause != nullptr;
        const blockid else_id = has_else ? append_block() : blockid(blocks_.size());
        const blockid join_id = append_block();

        terminate(terminator(jmp_if(condition, then_id, else_id)));

        current_ = then_id;
        emit_stmt(*if_stmt.body);
        const bool then_reaches_join = !terminated();
        if (then_reaches_join) {
            terminate(terminator(jmp(join_id)));
        }

        bool else_reaches_join = !has_else;
        if (has_else) {
            current_ = else_id;
            emit_stmt(*if_stmt.else_clause);
            else_reaches_join = !terminated();
            if (else_reaches_join) {
                terminate(terminator(jmp(join_id)));
            }
        }

        current_ = join_id;
        if (!then_reaches_join && !else_reaches_join) {
            terminate(terminator(unreachable{}));
        }
    }

    void emit_while(const sema::while_loop &loop) {
        const blockid header_id = append_block();
        const blockid body_id = append_block();
        const blockid exit_id = append_block();

        terminate(terminator(jmp(header_id)));

        current_ = header_id;
        const operand condition = emit_expr(*loop.condition);
        terminate(terminator(jmp_if(condition, body_id, exit_id)));

        current_ = body_id;
        loop_targets_.emplace_back(exit_id, header_id);
        emit_stmt(*loop.body);
        loop_targets_.pop_back();

        if (!terminated()) {
            terminate(terminator(jmp(header_id)));
        }

        current_ = exit_id;
    }

    operand emit_expr(const sema::expr &expr) {
        return std::visit(core::overloaded {
            [&](const sema::literal &literal) -> operand {
                return std::visit([](const auto &value) -> operand {
                    return operand(mir::literal(value));
                }, literal.value);
            },
            [&](const sema::variable &variable) -> operand {
                const mirid destination = next_mirid();
                emit(instruction(load(destination, local_map_.at(variable.id))));
                return operand(destination);
            },
            [&](const sema::function_ref &ref) -> operand {
                return operand(mir::function_ref(functionid(ref.id)));
            },
            [&](const sema::var_assign &assignment) -> operand {
                const operand value = emit_expr(*assignment.value);
                const auto *target = std::get_if<sema::variable>(&assignment.target->value);
                if (!target) {
                    FATAL("HIR assignment target is not a variable");
                }
                emit(instruction(store(local_map_.at(target->id), value, value)));
                return value;
            },
            [&](const sema::binary &binary) -> operand {
                if (binary.op == sema::binarytype::logical_and ||
                    binary.op == sema::binarytype::logical_or) {
                    return emit_short_circuit(binary);
                }

                const operand left = emit_expr(*binary.left);
                const operand right = emit_expr(*binary.right);
                const mirid destination = next_mirid();
                emit(instruction(mir::binary(
                    destination,
                    lower_binaryop(binary.op),
                    left,
                    right
                )));
                return operand(destination);
            },
            [&](const sema::unary &unary) -> operand {
                const operand value = emit_expr(*unary.operand);
                const mirid destination = next_mirid();
                emit(instruction(mir::unary(
                    destination,
                    unary.op == sema::unarytype::negate
                        ? mir::unarytype::negate
                        : mir::unarytype::logical_not,
                    value
                )));
                return operand(destination);
            },
            [&](const sema::call &call) -> operand {
                const operand callee = emit_expr(*call.callee);
                std::vector<operand> arguments;
                arguments.reserve(call.arguments.size());
                for (const sema::expr *argument : call.arguments) {
                    arguments.push_back(emit_expr(*argument));
                }

                const mirid destination = next_mirid();
                emit(instruction(mir::call(destination, callee, std::move(arguments))));
                return operand(destination);
            },
        }, expr.value);
    }

    operand emit_short_circuit(const sema::binary &binary) {
        const operand left = emit_expr(*binary.left);
        const localid result_local(locals_.size());
        locals_.push_back(core::type::bool_);

        const bool is_and = binary.op == sema::binarytype::logical_and;
        const blockid rhs_id = append_block();
        const blockid short_id = append_block();
        const blockid join_id = append_block();

        terminate(terminator(is_and
            ? jmp_if(left, rhs_id, short_id)
            : jmp_if(left, short_id, rhs_id)));

        current_ = short_id;
        const operand short_value(mir::literal(!is_and));
        emit(instruction(store(result_local, short_value, short_value)));
        terminate(terminator(jmp(join_id)));

        current_ = rhs_id;
        const operand right = emit_expr(*binary.right);
        emit(instruction(store(result_local, right, right)));
        terminate(terminator(jmp(join_id)));

        current_ = join_id;
        const mirid destination = next_mirid();
        emit(instruction(load(destination, result_local)));
        return operand(destination);
    }

    static mir::binarytype lower_binaryop(sema::binarytype op) {
        switch (op) {
            case sema::binarytype::add: return mir::binarytype::add;
            case sema::binarytype::sub: return mir::binarytype::sub;
            case sema::binarytype::mul: return mir::binarytype::mul;
            case sema::binarytype::div: return mir::binarytype::div;
            case sema::binarytype::logical_and: return mir::binarytype::logical_and;
            case sema::binarytype::logical_or: return mir::binarytype::logical_or;
            case sema::binarytype::equal: return mir::binarytype::equal;
            case sema::binarytype::not_equal: return mir::binarytype::not_equal;
            case sema::binarytype::greater: return mir::binarytype::greater;
            case sema::binarytype::greater_eq: return mir::binarytype::greater_equal;
            case sema::binarytype::less: return mir::binarytype::less;
            case sema::binarytype::less_eq: return mir::binarytype::less_equal;
        }
        FATAL("unknown binary operator");
    }

    const sema::function &source_;
    std::unordered_map<sema::localid, localid> local_map_;
    std::vector<core::type> locals_;
    std::vector<basic_block> blocks_;
    std::vector<std::pair<blockid, blockid>> loop_targets_;
    blockid current_;
    mirid next_mirid_;
};

} // namespace

builder::builder() = default;

mod builder::compile_program(const sema::program &program) {
    std::vector<function> functions;

    for (const sema::function *source : program.body) {
        functions.push_back(function_builder(*source).build());
    }

    return mod(std::move(functions));
}

} // namespace mir

} // namespace cbb
