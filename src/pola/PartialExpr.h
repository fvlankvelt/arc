#ifndef ARC_PARTIALEXPR_H
#define ARC_PARTIALEXPR_H

#include <memory>

#include "ExprBuilder.h"

class PartialType {
public:
    explicit PartialType(const int n_slots) : n_slots(n_slots), slots(n_slots) {
    }

    const int n_slots;

    void put(int idx, type_t* type) {
        slots.at(idx) = type;
    }

private:
    std::vector<type_t*> slots;
};

// Expressions can have type arguments - those need to be specified
// before the corresponding expressions can be bound to their slots.
// These can be submitted to MC exploration, just like expressions are.

class PartialExpr {
public:
    PartialExpr(ExprBuilder& builder, type_t* type, bool needs_type_argument = false) :
        needs_type_argument(needs_type_argument), builder(builder), type(type) {
    };

    virtual ~PartialExpr() = default;

    [[nodiscard]]
    const type_t* get_type() const {
        return type;
    }

    [[nodiscard]]
    virtual const operation_t operation() const = 0;

    bool needs_type_argument;

    [[nodiscard]]
    std::vector<type_t*> get_slots() const {
        assert(!needs_type_argument);
        return slots();
    }

    void put_expr(int idx, expr_t* expr) {
        assert(!needs_type_argument);
        put(idx, expr);
    }

    [[nodiscard]]
    expr_t* do_build() const {
        assert(!needs_type_argument);
        return build();
    }

protected:
    [[nodiscard]]
    virtual std::vector<type_t*> slots() const = 0;

    virtual void put(int idx, expr_t* expr) = 0;

    [[nodiscard]]
    virtual expr_t* build() const = 0;

    ExprBuilder& builder;
    type_t* type;
};

class TypedPartialExpr : public PartialExpr {
public:
    TypedPartialExpr(ExprBuilder& builder, type_t* type) :
        PartialExpr(builder, type, true), type_argument(nullptr) {
    };

    std::shared_ptr<PartialExpr> bind(type_t* arg_type) const {
        std::shared_ptr<TypedPartialExpr> result = clone();
        if (result->do_bind(arg_type)) {
            return result;
        }
        return nullptr;
    }

protected:
    [[nodiscard]]
    virtual std::shared_ptr<TypedPartialExpr> clone() const = 0;

    [[nodiscard]]
    virtual bool do_bind(type_t* arg_type) {
        assert(needs_type_argument);
        type_argument = arg_type;
        needs_type_argument = false;
        return true;
    }

    type_t* type_argument;
};

class FuncExpr : public PartialExpr {
public:
    FuncExpr(ExprBuilder& builder, type_t* func_type) :
        PartialExpr(builder, func_type) {
        assert(func_type->kind == FUNC_KIND);
        body = nullptr;
    }

    const operation_t operation() const override {
        return FUNC;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {type->function.return_type};
    }

    void put(int idx, expr_t* expr) override {
        assert(idx == 0);
        assert(expr->type == type->function.return_type);
        body = expr;
    }

    expr_t* build() const override {
        return builder.func_expr(
            type->function.argument_type,
            body
        );
    }

private:
    expr_t* body;
};

class EvalExpr : public TypedPartialExpr {
public:
    EvalExpr(ExprBuilder& builder, type_t* result_type) :
        TypedPartialExpr(builder, result_type), func_type(0) {
        function = nullptr;
        argument = nullptr;
    }

    const operation_t operation() const override {
        return EVAL;
    }

protected:
    std::shared_ptr<TypedPartialExpr> clone() const override {
        return std::make_shared<EvalExpr>(*this);
    }

    bool do_bind(type_t* arg_type) override {
        func_type = builder.func_type(type, arg_type);
        return TypedPartialExpr::do_bind(arg_type);
    }

    std::vector<type_t*> slots() const override {
        return {
            func_type,
            type_argument,
        };
    }

    void put(int idx, expr_t* expr) override {
        switch (idx) {
        case 0:
            assert(expr->type == func_type);
            function = expr;
            break;
        case 1:
            assert(expr->type == type_argument);
            argument = expr;
            break;
        default:
            assert(false);
        }
    }

    expr_t* build() const override {
        return builder.eval_expr(
            function,
            argument
        );
    }

private:
    type_t* func_type;

    expr_t* function;
    expr_t* argument;
};

class BoolExpr : public PartialExpr {
public:
    BoolExpr(ExprBuilder& builder, operation_t operation) :
        PartialExpr(builder, builder.bool_type()), _operation(operation) {
        assert(operation == AND || operation == OR || operation == NOT);
        first = nullptr;
        second = nullptr;
    }

    const operation_t operation() const override {
        return _operation;
    }

protected:
    std::vector<type_t*> slots() const override {
        switch (_operation) {
        case NOT:
            return {builder.bool_type()};
        default:
            return {builder.bool_type(), builder.bool_type()};
        }
    }

    void put(int idx, expr_t* expr) override {
        assert((_operation == NOT && idx < 1) || idx < 2);
        assert(expr->type == builder.bool_type());
        if (idx == 0) {
            first = expr;
        }
        else {
            second = expr;
        }
    }

    expr_t* build() const override {
        switch (_operation) {
        case NOT:
            return builder.not_expr(first);
        default:
            return builder.andor_expr(_operation, first, second);
        }
    }

private:
    operation_t _operation;
    expr_t* first;
    expr_t* second;
};

class IfExpr : public PartialExpr {
public:
    IfExpr(ExprBuilder& builder, type_t* type) :
        PartialExpr(builder, type) {
        predicate = nullptr;
        _then = nullptr;
        _else = nullptr;
    }

    const operation_t operation() const override {
        return IF;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {
            builder.bool_type(),
            type,
            type,
        };
    }

    void put(int idx, expr_t* expr) override {
        switch (idx) {
        case 0:
            assert(expr->type == builder.bool_type());
            predicate = expr;
            break;
        case 1:
            assert(expr->type == type);
            _then = expr;
            break;
        case 2:
            assert(expr->type == type);
            _else = expr;
            break;
        default:
            assert(false);
        }
    }

    expr_t* build() const override {
        return builder.if_expr(predicate, _then, _else);
    }

private:
    expr_t* predicate;
    expr_t* _then;
    expr_t* _else;
};

class EqExpr : public TypedPartialExpr {
public:
    EqExpr(ExprBuilder& builder) :
        TypedPartialExpr(builder, builder.bool_type()) {
        left = nullptr;
        right = nullptr;
    }

    const operation_t operation() const override {
        return EQ;
    }

protected:
    std::shared_ptr<TypedPartialExpr> clone() const override {
        return std::make_shared<EqExpr>(*this);
    }

    std::vector<type_t*> slots() const override {
        return {type_argument, type_argument};
    }

    void put(int idx, expr_t* expr) override {
        assert(idx < 2);
        assert(expr->type == type_argument);
        if (!idx) {
            left = expr;
        }
        else {
            right = expr;
        }
    }

    expr_t* build() const override {
        return builder.eq_expr(left, right);
    }

private:
    expr_t* left;
    expr_t* right;
};

class ArithExpr : public PartialExpr {
public:
    ArithExpr(ExprBuilder& builder, operation_t operation) :
        PartialExpr(builder, builder.int_type()),
        _operation(operation) {
        assert(operation == ADD || operation == SUB || operation == MUL || operation == DIV);
        first = nullptr;
        second = nullptr;
    }

    const operation_t operation() const override {
        return _operation;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {builder.int_type(), builder.int_type()};
    }

    void put(int idx, expr_t* expr) override {
        assert(idx < 2);
        assert(expr->type == builder.int_type());
        if (!idx) {
            first = expr;
        }
        else {
            second = expr;
        }
    }

    expr_t* build() const override {
        return builder.int_expr(_operation, first, second);
    }

private:
    operation_t _operation;
    expr_t* first;
    expr_t* second;
};

class ConsExpr : public PartialExpr {
public:
    ConsExpr(ExprBuilder& builder, type_t* element_type) :
        PartialExpr(builder, builder.list_type(element_type)),
        element_type(element_type) {
        head = nullptr;
        tail = nullptr;
    }

    const operation_t operation() const override {
        return CONS;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {element_type, type};
    }

    void put(int idx, expr_t* expr) override {
        switch (idx) {
        case 0:
            assert(expr->type == element_type);
            head = expr;
            break;
        case 1:
            assert(expr->type == type);
            tail = expr;
            break;
        default:
            assert(false);
        }
    }

    expr_t* build() const override {
        return builder.cons_expr(head, tail);
    }

private:
    type_t* element_type;
    expr_t* head;
    expr_t* tail;
};

class ElemExpr : public TypedPartialExpr {
public:
    ElemExpr(ExprBuilder& builder, type_t* type) :
        TypedPartialExpr(builder, type), nonempty_type(nullptr) {
        list = nullptr;
        empty = nullptr;
        nonempty = nullptr;
    }

    const operation_t operation() const override {
        return ELEM;
    }

protected:
    std::shared_ptr<TypedPartialExpr> clone() const override {
        return std::make_shared<ElemExpr>(*this);
    }

    bool do_bind(type_t* elem_type) override {
        nonempty_type = builder.func_type(
            builder.func_type(
                type,
                builder.list_type(elem_type)
            ),
            elem_type
        );
        return TypedPartialExpr::do_bind(elem_type);
    }

    std::vector<type_t*> slots() const override {
        return {
            builder.list_type(type_argument),
            type,
            nonempty_type
        };
    }

    void put(int idx, expr_t* expr) override {
        switch (idx) {
        case 0:
            assert(expr->type == builder.list_type(type_argument));
            list = expr;
            break;
        case 1:
            assert(expr->type == type);
            empty = expr;
            break;
        case 2:
            assert(expr->type == nonempty_type);
            nonempty = expr;
            break;
        default:
            assert(false);
        }
    }

    expr_t* build() const override {
        return builder.elem_expr(list, empty, nonempty);
    }

private:
    type_t* nonempty_type;
    expr_t* list;
    expr_t* empty;
    expr_t* nonempty;
};

class PairExpr : public PartialExpr {
public:
    PairExpr(ExprBuilder& builder, type_t* pair_type) :
        PartialExpr(builder, pair_type) {
        assert(pair_type->kind == PAIR_KIND);
        left = nullptr;
        right = nullptr;
    }

    const operation_t operation() const override {
        return PAIR;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {type->pair.left_type, type->pair.right_type};
    }

    void put(int idx, expr_t* expr) override {
        switch (idx) {
        case 0:
            assert(expr->type == type->pair.left_type);
            left = expr;
            break;
        case 1:
            assert(expr->type == type->pair.right_type);
            right = expr;
            break;
        default:
            assert(false);
        }
    }

    expr_t* build() const override {
        return builder.pair_expr(left, right);
    }

private:
    expr_t* left;
    expr_t* right;
};

class LeftRightExpr : public TypedPartialExpr {
public:
    LeftRightExpr(ExprBuilder& builder, operation_t operation, type_t* result_type) :
        TypedPartialExpr(builder, result_type), _operation(operation) {
        assert(operation == LEFT || operation == RIGHT);
        upstream = nullptr;
    }

    const operation_t operation() const override {
        return _operation;
    }

protected:
    std::shared_ptr<TypedPartialExpr> clone() const override {
        return std::make_shared<LeftRightExpr>(*this);
    }

    bool do_bind(type_t* pair_type) override {
        if (pair_type->kind != PAIR_KIND
            || (_operation == LEFT && pair_type->pair.left_type != type)
            || (_operation == RIGHT && pair_type->pair.right_type != type)
        ) {
            return false;
        }
        return TypedPartialExpr::do_bind(pair_type);
    }

    std::vector<type_t*> slots() const override {
        return {type_argument};
    }

    void put(int idx, expr_t* expr) override {
        assert(idx == 0);
        assert(expr->type == type_argument);
        upstream = expr;
    }

    expr_t* build() const override {
        return builder.leftright_expr(_operation, upstream);
    }

private:
    operation_t _operation;
    expr_t* upstream;
};

class EitherExpr : public PartialExpr {
public:
    EitherExpr(ExprBuilder& builder, type_t* either_type, bool is_left) :
        PartialExpr(builder, either_type), is_left(is_left) {
        value = nullptr;
    }

    const operation_t operation() const override {
        return EITHER;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {is_left ? type->either.left_type : type->either.right_type};
    }

    void put(int idx, expr_t* expr) override {
        assert(!idx);
        assert(expr->type == (is_left ? type->either.left_type : type->either.right_type));
        value = expr;
    }

    expr_t* build() const override {
        return builder.either_expr(value, is_left ? type->either.right_type : type->either.left_type, is_left);
    }

private:
    bool is_left;
    expr_t* value;
};

class SwitchExpr : public TypedPartialExpr {
public:
    SwitchExpr(ExprBuilder& builder, type_t* type) :
        TypedPartialExpr(builder, type), map_left_type(nullptr), map_right_type(nullptr) {
        either = nullptr;
        map_left = nullptr;
        map_right = nullptr;
    }

    const operation_t operation() const override {
        return SWITCH;
    }

protected:
    std::shared_ptr<TypedPartialExpr> clone() const override {
        return std::make_shared<SwitchExpr>(*this);
    }

    bool do_bind(type_t* either_type) override {
        if (either_type->kind != EITHER_KIND) {
            return false;
        }
        map_left_type = builder.func_type(type, either_type->either.left_type);
        map_right_type = builder.func_type(type, either_type->either.right_type);
        return TypedPartialExpr::do_bind(either_type);
    }

    std::vector<type_t*> slots() const override {
        return {
            type_argument,
            map_left_type,
            map_right_type,
        };
    }

    void put(int idx, expr_t* expr) override {
        switch (idx) {
        case 0:
            assert(expr->type == type_argument);
            either = expr;
            break;
        case 1:
            assert(expr->type == map_left_type);
            map_left = expr;
            break;
        case 2:
            assert(expr->type == map_right_type);
            map_right = expr;
            break;
        default:
            assert(false);
        }
    }

    expr_t* build() const override {
        return builder.switch_expr(either, map_left, map_right);
    }

private:
    type_t* map_left_type;
    type_t* map_right_type;
    expr_t* either;
    expr_t* map_left;
    expr_t* map_right;
};

class PrimitiveExpr : public PartialExpr {
public:
    PrimitiveExpr(ExprBuilder& builder, type_t* type) :
        PartialExpr(builder, type), _bool(false), _int(0), ref_type(nullptr) {
        assert(type->kind == BOOL_KIND || type->kind == INT_KIND || type->kind == TYPE_KIND || type->kind == LIST_KIND);
    }

    void set_bool(bool v) {
        assert(type->kind == BOOL_KIND);
        _bool = v;
    }

    void set_int(int v) {
        assert(type->kind == INT_KIND);
        _int = v;
    }

    void set_type(type_t* type) {
        assert(type->kind == TYPE_KIND);
        ref_type = type;
    }

    const operation_t operation() const override {
        return PRIMITIVE;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {};
    }

    void put(int idx, expr_t* expr) override {
        assert(false);
    }

    expr_t* build() const override {
        switch (type->kind) {
        case BOOL_KIND:
            return builder.bool_primitive(_bool);
        case INT_KIND:
            return builder.int_primitive(_int);
        case TYPE_KIND:
            return builder.type_expr(ref_type);
        case LIST_KIND:
            return builder.empty(type->list.element_type);
        default:
            assert(false);
        }
    }

private:
    bool _bool;
    int _int;
    type_t* ref_type;
};

class ReferenceExpr : public PartialExpr {
public:
    ReferenceExpr(ExprBuilder& builder, type_t* type) :
        PartialExpr(builder, type) {
        index = 0;
    }

    void set_index(int idx) {
        this->index = idx;
    }

    const operation_t operation() const override {
        return REFERENCE;
    }

protected:
    std::vector<type_t*> slots() const override {
        return {};
    }

    void put(int idx, expr_t* expr) override {
        assert(false);
    }

    expr_t* build() const override {
        return builder.ref_expr(type, index);
    }

private:
    int index;
};


#endif //ARC_PARTIALEXPR_H
