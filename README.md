# Compiler Code Optimization Toolkit (TAC)

A C++17 Three-Address Code (TAC) optimizer built for a Compiler Design lab. It parses TAC instructions into quadruples, runs multiple optimization passes until convergence, logs every transformation, and reports instruction count reduction.

## Optimization Passes

- **Constant Propagation (`const-prop`):** Replaces variables holding known constants with their constant values.
- **Constant Folding (`const-fold`):** Evaluates constant arithmetic expressions (`+`, `-`, `*`, `/`) at compile time.
- **Algebraic Simplification & Strength Reduction (`simplify`):** Simplifies identity and zero operations (such as `x + 0`, `x * 1`, `x * 0`, `x - x`) and rewrites `y * 2` as `y + y`.
- **Copy Propagation (`copy-prop`):** Substitutes copied variables (`a = b`) with their original variable when still valid.
- **Common Subexpression Elimination (`cse`):** Reuses previously computed results for matching expressions (including commutative `+` and `*`), invalidating entries when operands change.
- **Dead Code Elimination (`dce`):** Performs a backward liveness pass from `live_out` variables and drops assignments that do not affect live outputs.

## Project Structure

```text
.
├── tac_opt.cpp   # Quadruple parser, tac_opt namespace, optimizer passes, and CLI report
└── README.md
