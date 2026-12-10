/* ************************ EVOLUTIONARY PROGRAMMING - INSTRUCTION OPCODE PROFILE -
 * *********************************** */

#pragma once

#include <array>

#include <instruction.hh>

using instructionOpcodeWeights_t = std::array<double, INSTRUCTION_TYPE_COUNT>;

// Default opcode profile (ordered exactly as instructionTypeT enum values).
// Higher weight => opcode is picked more often.
// Lower weight => opcode is picked less often.
// 0.0 => never picked (unless all are zero, then fallback logic applies in mutation).

// Rationale by group:

// Core arithmetic gets highest mass.
// ADD=5.0, SUB=4.0, MUL=4.0, DIV=3.0, COPY=3.0
// These are the main building blocks of most useful expressions, so they should appear often.

// Risky arithmetic is present but downweighted.
// INV=1.0, EXP=0.2, LOG=0.4
// Even with protections (EXP clamp at instruction.hh (line 149), protected LOG at instruction.hh (line 168)), these can still destabilize search if over-sampled.

// Stable nonlinearities are favored.
// TANH=1.0, SOFTSIGN=1.4, SIGMOID=1.4 (instruction.hh (line 129))
// They add expressive nonlinearity while staying bounded, so they are safer for evolution than raw EXP/LOG.

// Simple shaping ops stay medium.
// CHG_SIGN=1.5, ABS=1.0, MAX=1.5, MIN=1.5, SIGN=1.2
// Useful for clipping, normalization, and decision shaping, but not as foundational as core arithmetic.

// Branchless boolean ops are intentionally medium.
// GT=1.2, LT=1.2, EQ=0.8 (instruction.hh (line 201))
// They improve evolvability for decision logic without forcing jumps. EQ is lower because exact-ish equality is less frequently useful in noisy numeric contexts.

// Discretization is kept low.
// ROUND=0.7
// You kept one discretizer and downweighted it to avoid early quantization dominating continuous control.

// Control flow is available but constrained.
// JMP=0.9, JMP_GE=0.9, LOOP=0.6
// Enough for structured programs, but low enough to reduce bloat/loop-heavy genomes.
constexpr instructionOpcodeWeights_t DEFAULT_INSTRUCTION_OPCODE_PROFILE = {
    2.0, // INC
    1.5, // DEC
    5.0, // ADD
    4.0, // SUB
    4.0, // MUL
    3.0, // DIV
    1.0, // INV
    1.5, // CHG_SIGN
    1.0, // ABS
    0.8, // SIN
    0.8, // COS
    1.0, // TANH
    1.4, // SOFTSIGN
    1.4, // SIGMOID
    0.2, // EXP
    1.0, // SQRT
    0.4, // LOG
    1.5, // MAX
    1.5, // MIN
    3.0, // COPY
    1.2, // SIGN
    1.2, // GT
    1.2, // LT
    0.8, // EQ
    0.7, // ROUND
    0.9, // JMP
    0.9, // JMP_GE
    0.6, // LOOP
};

static_assert(DEFAULT_INSTRUCTION_OPCODE_PROFILE.size() == INSTRUCTION_TYPE_COUNT,
              "DEFAULT_INSTRUCTION_OPCODE_PROFILE must define all opcodes.");
