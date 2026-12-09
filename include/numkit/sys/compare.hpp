// include/numkit/sys/compare.hpp
//
// Fast-path relational comparison contract (`==`, `~=`, `<`, `>`, `<=`, `>=`)
// forwarding to `keel::vmath::{cmp_vv, cmp_vs, cmp_int_vs_f64}`.
#pragma once

#include <keel/core.h>
#include <keel/memory.h>
#include <numkit/value/value.hpp>

namespace numkit::sys {

namespace detail {

enum class CmpKind : keel::u8 { Eq, Ne, Lt, Gt, LE, GE };

constexpr CmpKind flipCmp(CmpKind op) noexcept
{
    switch (op) {
    case CmpKind::Eq: return CmpKind::Eq;
    case CmpKind::Ne: return CmpKind::Ne;
    case CmpKind::Lt: return CmpKind::Gt;
    case CmpKind::Gt: return CmpKind::Lt;
    case CmpKind::LE: return CmpKind::GE;
    case CmpKind::GE: return CmpKind::LE;
    }
    return op;
}

inline bool isRealComparable(const Value &v) noexcept
{
    return (v.isNumeric() || v.isLogical()) && !v.isComplex();
}

inline bool compatibleShape(const Value &a, const Value &b) noexcept
{
    if (a.isScalar() || b.isScalar())
        return true;
    return a.dims() == b.dims();
}

inline bool isU8Like(const Value &v) noexcept
{
    const ValueType t = v.type();
    return t == ValueType::UINT8 || t == ValueType::LOGICAL;
}

inline const keel::u8 *u8LikeData(const Value &v)
{
    return (v.type() == ValueType::LOGICAL) ? v.logicalData() : v.uint8Data();
}

inline bool isSupportedScalar(const Value &v, keel::f64 &outS) noexcept
{
    if (!v.isScalar() || v.isComplex())
        return false;
    const ValueType t = v.type();
    if (t == ValueType::DOUBLE || t == ValueType::SINGLE
        || t == ValueType::LOGICAL || t == ValueType::UINT8
        || t == ValueType::INT8 || t == ValueType::INT16
        || t == ValueType::INT32 || t == ValueType::UINT16
        || t == ValueType::UINT32) {
        outS = v.toScalar();
        return true;
    }
    return false;
}

} // namespace detail

[[nodiscard]] Value eqFast(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value neFast(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ltFast(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value gtFast(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value leFast(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value geFast(const Value &a, const Value &b, keel::Allocator *mr = nullptr);

} // namespace numkit::sys
