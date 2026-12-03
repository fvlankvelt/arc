#ifndef ARC_SLOT_H
#define ARC_SLOT_H

#include "PartialExpr.h"

struct Context {
    std::shared_ptr<PartialExpr> expr;
    std::shared_ptr<Context> parent;

    explicit Context(
        const std::shared_ptr<PartialExpr>& expr,
        const std::shared_ptr<Context>& parent
    ) : expr(expr), parent(parent) {
    }
};

class Slot {
public:
    Slot(type_t* type, const int index, const std::shared_ptr<Context>& context) :
        _type(type), index(index), context(context) {
    }

    /**
     * A set of candidates for each slot is created.  All of those are evaluated in parallel, where
     * each candidate only gets to see the input/output data and the syntax tree as it has been constructed
     * so far.
     *
     * Each slot gets a categorical distribution (softmax) over its candidates.  All slots with an entropy
     * below a threshold can be filled (Thompson sampling), or just the slot with the lowest entropy if none
     * are below the threshold.
     *
     * When expanding the tree, before expressions can be created, types must be selected.
     */
    std::vector<std::shared_ptr<PartialExpr>> create_candidates(ExprBuilder& builder);

    const int index;
    const std::shared_ptr<Context> context;

private:
    type_t* _type;
};


#endif //ARC_SLOT_H
