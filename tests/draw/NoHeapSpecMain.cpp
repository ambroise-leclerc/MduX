/**
 * @file NoHeapSpecMain.cpp
 * @brief Entry point for mdux.draw's no-heap executable (#397).
 *
 * @compliance ADR-004 Trust zones in C++ (governed zone)
 *
 * Separate from draw_spec because this binary replaces the global `operator new` family, and that
 * replacement may be defined in exactly one translation unit per binary. Keeping it apart also lets
 * draw_spec run against the ordinary allocator, as every other suite does.
 */

import std;
import speclab;

#include "../framework/SpecLabBridge.hpp"

int main(int argc, char** argv) {
    return mdux::spec::main(argc, argv, "MduX Draw No-Heap Spec");
}
