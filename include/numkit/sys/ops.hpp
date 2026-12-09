// include/numkit/sys/ops.hpp
//
// L0 elementwise arithmetic, relational, logical, bitwise, unary, and
// transpose operations over `numkit::Value`.
// Excludes matrix linear-algebra operators (`mtimes`, `mrdivide`, `mldivide`, `mpower`).
#pragma once

#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>

#include <numkit/sys/broadcast.hpp>
#include <numkit/sys/compare.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/value.hpp>

namespace numkit::sys {

// ── Elementwise Arithmetic ───────────────────────────────────────────────
[[nodiscard]] Value plus(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value minus(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value times(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value rdivide(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ldivide(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value elementPower(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value power(const Value &a, const Value &b, keel::Allocator *mr = nullptr);

[[nodiscard]] Value idivide(const Value &a, const Value &b, keel::StringRef mode = "fix",
                            keel::Allocator *mr = nullptr);
[[nodiscard]] Value idivide(const Value &a, const Value &b, const Value &opt,
                            keel::Allocator *mr = nullptr);

// ── Unary Operators & Transposition ──────────────────────────────────────
[[nodiscard]] Value uplus(const Value &a, keel::Allocator *mr = nullptr);
[[nodiscard]] Value uminus(const Value &a, keel::Allocator *mr = nullptr);
[[nodiscard]] Value transposeNC(const Value &a, keel::Allocator *mr = nullptr);
[[nodiscard]] inline Value transpose(const Value &a, keel::Allocator *mr = nullptr) { return transposeNC(a, mr); }
[[nodiscard]] Value ctranspose(const Value &a, keel::Allocator *mr = nullptr);

// ── Relational & Logical Operations ──────────────────────────────────────
[[nodiscard]] Value eq(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ne(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value lt(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value le(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value gt(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ge(const Value &a, const Value &b, keel::Allocator *mr = nullptr);

[[nodiscard]] Value logical_and(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value logical_or(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value logical_not(const Value &a, keel::Allocator *mr = nullptr);
[[nodiscard]] Value logical_xor(const Value &a, const Value &b, keel::Allocator *mr = nullptr);

[[nodiscard]] inline Value and_op(const Value &a, const Value &b, keel::Allocator *mr = nullptr) { return logical_and(a, b, mr); }
[[nodiscard]] inline Value or_op(const Value &a, const Value &b, keel::Allocator *mr = nullptr) { return logical_or(a, b, mr); }
[[nodiscard]] inline Value not_op(const Value &a, keel::Allocator *mr = nullptr) { return logical_not(a, mr); }
[[nodiscard]] inline Value xor_op(const Value &a, const Value &b, keel::Allocator *mr = nullptr) { return logical_xor(a, b, mr); }
[[nodiscard]] inline Value logicalAnd(const Value &a, const Value &b, keel::Allocator *mr = nullptr) { return logical_and(a, b, mr); }
[[nodiscard]] inline Value logicalOr(const Value &a, const Value &b, keel::Allocator *mr = nullptr) { return logical_or(a, b, mr); }
[[nodiscard]] inline Value logicalNot(const Value &a, keel::Allocator *mr = nullptr) { return logical_not(a, mr); }
[[nodiscard]] inline Value logicalXor(const Value &a, const Value &b, keel::Allocator *mr = nullptr) { return logical_xor(a, b, mr); }

// ── Bitwise Operations ───────────────────────────────────────────────────
[[nodiscard]] Value bitand_(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitand_(const Value &a, const Value &b, const Value &assumedType, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitor_(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitor_(const Value &a, const Value &b, const Value &assumedType, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitxor_(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitxor_(const Value &a, const Value &b, const Value &assumedType, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitshift(const Value &a, const Value &k, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitshift(const Value &a, const Value &k, const Value &assumedType, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitcmp(const Value &a, keel::i32 width = 64, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitcmp(const Value &a, const Value &assumedTypeOrWidth, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitset(const Value &a, const Value &n, const Value &val = Value(), keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitset(const Value &a, const Value &n, const Value &val, const Value &assumedType, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitget(const Value &a, const Value &n, keel::Allocator *mr = nullptr);
[[nodiscard]] Value bitget(const Value &a, const Value &n, const Value &assumedType, keel::Allocator *mr = nullptr);

} // namespace numkit::sys
