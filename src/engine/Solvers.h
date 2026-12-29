#ifndef SOLVERS_H
#define SOLVERS_H

#include "Models/ProcessingContext.h"

// Deconvolution method. Replaces the blurred channel in context.workspace.matrix by the restored one
class Solver {

public:
    virtual ~Solver() {}
    // Returns false if processing was canceled, content of the matrix is undefined in this case
    virtual bool solve(ProcessingContext& context) const = 0;
};

// Both preview methods take only a few FFTs, so they are never canceled
class WienerSolver : public Solver {

public:
    bool solve(ProcessingContext& context) const;
};

class TikhonovSolver : public Solver {

public:
    bool solve(ProcessingContext& context) const;
};

// Iterative method with Total Variation prior, it is used for High-Quality mode
class TotalVariationSolver : public Solver {

public:
    explicit TotalVariationSolver(int iterationsCount);
    bool solve(ProcessingContext& context) const;

private:
    int iterationsCount;
};

#endif // SOLVERS_H
