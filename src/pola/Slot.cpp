#include "Slot.h"

#include <memory>

std::vector<std::shared_ptr<PartialExpr>> Slot::create_candidates(ExprBuilder& builder) {
    std::vector<std::shared_ptr<PartialExpr>> candidates(0);
    std::vector<std::shared_ptr<TypedPartialExpr>> partials(0);
    switch (this->_type->kind) {
    case BOOL_KIND:
        {
            const std::shared_ptr<PrimitiveExpr> true_expr = std::make_shared<PrimitiveExpr>(builder, this->_type);
            true_expr->set_bool(true);
            candidates.push_back(true_expr);

            const std::shared_ptr<PrimitiveExpr> false_expr = std::make_shared<PrimitiveExpr>(builder, this->_type);
            false_expr->set_bool(false);
            candidates.push_back(false_expr);

            partials.push_back(std::make_shared<EqExpr>(builder));
        }
        break;
    case INT_KIND:
        for (int i = 0; i <= 10; i++) {
            std::shared_ptr<PrimitiveExpr> int_expr = std::make_shared<PrimitiveExpr>(builder, this->_type);
            int_expr->set_int(i);
            candidates.push_back(int_expr);
        }
        for (operation_t op : {ADD, SUB, MUL, DIV}) {
            candidates.push_back(std::make_shared<ArithExpr>(builder, op));
        }
        break;
    case TYPE_KIND:
        for (auto& type : builder.list_types()) {
            std::shared_ptr<PrimitiveExpr> type_expr = std::make_shared<PrimitiveExpr>(builder, this->_type);
            type_expr->set_type(type);
            candidates.push_back(type_expr);
        }
        break;
    case TYPE_REFERENCE_KIND:
        //
        break;
    case FUNC_KIND:
        candidates.push_back(std::make_shared<FuncExpr>(builder, this->_type));
        break;
    case LIST_KIND:
        candidates.push_back(std::make_shared<PrimitiveExpr>(builder, this->_type));
        candidates.push_back(std::make_shared<ConsExpr>(builder, this->_type->list.element_type));
        break;
    case PAIR_KIND:
        candidates.push_back(std::make_shared<PairExpr>(builder, this->_type));
        break;
    case EITHER_KIND:
        candidates.push_back(std::make_shared<EitherExpr>(builder, this->_type, true));
        candidates.push_back(std::make_shared<EitherExpr>(builder, this->_type, false));
        break;
    }

    // from an if
    candidates.push_back(std::make_shared<IfExpr>(builder, this->_type));

    // add references to arguments on the stack
    {
        std::shared_ptr context(this->context);
        int ref_counter = 0;
        while (context) {
            if (context->expr->operation() == FUNC) {
                const type_t* type = context->expr->get_type();
                if (type->function.argument_type == this->_type) {
                    std::shared_ptr<ReferenceExpr> ref_expr(new ReferenceExpr(builder, this->_type));
                    ref_expr->set_index(ref_counter);
                    candidates.push_back(ref_expr);
                    ref_counter++;
                }
            }
            context = context->parent;
        }
    }

    // from an eval, fold / elem, left/right from a pair, either
    // these operations need a type argument
    partials.push_back(std::make_shared<EvalExpr>(builder, this->_type));
    partials.push_back(std::make_shared<ElemExpr>(builder, this->_type));
    partials.push_back(std::make_shared<LeftRightExpr>(builder, LEFT, this->_type));
    partials.push_back(std::make_shared<LeftRightExpr>(builder, RIGHT, this->_type));
    partials.push_back(std::make_shared<SwitchExpr>(builder, this->_type));

    for (auto& partial : partials) {
        for (auto& type : builder.list_types()) {
            if (std::shared_ptr<PartialExpr> bound = partial->bind(type)) {
                candidates.push_back(bound);
            }
        }
    }

    // types on the stack can also function as type arguments
    {
        std::shared_ptr context(this->context);
        int ref_counter = 0;
        while (context) {
            if (context->expr->operation() == FUNC) {
                const type_t* type = context->expr->get_type();
                if (type->function.argument_type->kind == TYPE_KIND) {
                    type_t* ref_type = builder.ref_type(ref_counter++);
                    for (auto& partial : partials) {
                        if (std::shared_ptr<PartialExpr> bound = partial->bind(ref_type)) {
                            candidates.push_back(bound);
                        }
                    }
                }
            }
            context = context->parent;
        }
    }

    return candidates;
}

