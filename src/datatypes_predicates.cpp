// src/datatypes_predicates.cpp
//
// Type, shape, NaN/Inf/finite, missing, order, and class predicates.

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/vmath.h>

#include <numkit/sys/datatypes.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/value_type.hpp>

namespace numkit::sys {
namespace {

inline bool typeHasMissing(ValueType t) noexcept
{
    return t == ValueType::DOUBLE || t == ValueType::SINGLE;
}

enum class SortMode { Ascend, Descend, Monotonic, StrictAscend, StrictDescend };

inline bool readSortMode(const Value &m, SortMode &out)
{
    out = SortMode::Ascend;
    if (m.isEmpty()) return true;
    if (!m.isText()) return false;
    auto s = m.toString();
    s.to_ascii_lower_in_place();
    if (s == "ascend")        { out = SortMode::Ascend;        return true; }
    if (s == "descend")       { out = SortMode::Descend;       return true; }
    if (s == "monotonic")     { out = SortMode::Monotonic;     return true; }
    if (s == "strictascend")  { out = SortMode::StrictAscend;  return true; }
    if (s == "strictdescend") { out = SortMode::StrictDescend; return true; }
    return false;
}

inline bool runSorted(const keel::f64 *first, keel::usize n, SortMode mode) noexcept
{
    if (n < 2u) return true;
    for (keel::usize i = 0u; i < n; ++i)
        if (keel::is_nan(first[i])) return false;

    switch (mode) {
    case SortMode::Ascend:
        for (keel::usize i = 1u; i < n; ++i) if (first[i] < first[i - 1u]) return false;
        return true;
    case SortMode::Descend:
        for (keel::usize i = 1u; i < n; ++i) if (first[i] > first[i - 1u]) return false;
        return true;
    case SortMode::StrictAscend:
        for (keel::usize i = 1u; i < n; ++i) if (first[i] <= first[i - 1u]) return false;
        return true;
    case SortMode::StrictDescend:
        for (keel::usize i = 1u; i < n; ++i) if (first[i] >= first[i - 1u]) return false;
        return true;
    case SortMode::Monotonic: {
        bool asc = true, desc = true;
        for (keel::usize i = 1u; i < n; ++i) {
            if (first[i] < first[i - 1u]) asc = false;
            if (first[i] > first[i - 1u]) desc = false;
        }
        return asc || desc;
    }
    }
    return true;
}

} // namespace

Value isnumeric(const Value &x, keel::Allocator *mr) { return Value::logicalScalar(x.isNumeric(), mr); }
Value islogical(const Value &x, keel::Allocator *mr) { return Value::logicalScalar(x.isLogical(), mr); }
Value ischar(const Value &x, keel::Allocator *mr)    { return Value::logicalScalar(x.isChar(), mr); }
Value isstring(const Value &x, keel::Allocator *mr)  { return Value::logicalScalar(x.isString(), mr); }
Value iscell(const Value &x, keel::Allocator *mr)    { return Value::logicalScalar(x.isCell(), mr); }
Value isstruct(const Value &x, keel::Allocator *mr)  { return Value::logicalScalar(x.isStruct(), mr); }
Value isempty(const Value &x, keel::Allocator *mr)   { return Value::logicalScalar(x.isEmpty(), mr); }
Value isscalar(const Value &x, keel::Allocator *mr)  { return Value::logicalScalar(x.isScalar(), mr); }
Value isinteger(const Value &x, keel::Allocator *mr) { return Value::logicalScalar(isIntegerType(x.type()), mr); }
Value isfloat(const Value &x, keel::Allocator *mr)   { return Value::logicalScalar(isFloatType(x.type()), mr); }
Value issingle(const Value &x, keel::Allocator *mr)  { return Value::logicalScalar(x.type() == ValueType::SINGLE || x.type() == ValueType::COMPLEX_SINGLE, mr); }
Value issparse(const Value &, keel::Allocator *mr)   { return Value::logicalScalar(false, mr); }

Value isnan(const Value &x, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (x.isScalar() && x.type() == ValueType::DOUBLE)
        return Value::logicalScalar(keel::is_nan(x.toScalar()), p);
    auto r = createLike(x, ValueType::LOGICAL, p);
    const keel::usize n = x.numel();
    if (n == 0u) return r;
    if (x.type() == ValueType::COMPLEX)             keel::vmath::is_nan_mask<keel::c64>(x.complexData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::COMPLEX_SINGLE) keel::vmath::is_nan_mask<keel::c32>(x.complexSingleData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::DOUBLE)         keel::vmath::is_nan_mask<keel::f64>(x.doubleData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::SINGLE)         keel::vmath::is_nan_mask<keel::f32>(x.singleData(), r.logicalDataMut(), n);
    else keel::mem_zero(r.logicalDataMut(), n);
    return r;
}

Value isinf(const Value &x, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (x.isScalar() && x.type() == ValueType::DOUBLE)
        return Value::logicalScalar(keel::is_inf(x.toScalar()), p);
    auto r = createLike(x, ValueType::LOGICAL, p);
    const keel::usize n = x.numel();
    if (n == 0u) return r;
    if (x.type() == ValueType::COMPLEX)             keel::vmath::is_inf_mask<keel::c64>(x.complexData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::COMPLEX_SINGLE) keel::vmath::is_inf_mask<keel::c32>(x.complexSingleData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::DOUBLE)         keel::vmath::is_inf_mask<keel::f64>(x.doubleData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::SINGLE)         keel::vmath::is_inf_mask<keel::f32>(x.singleData(), r.logicalDataMut(), n);
    else keel::mem_zero(r.logicalDataMut(), n);
    return r;
}

Value isfinite(const Value &x, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (x.isScalar() && x.type() == ValueType::DOUBLE)
        return Value::logicalScalar(keel::is_finite(x.toScalar()), p);
    auto r = createLike(x, ValueType::LOGICAL, p);
    const keel::usize n = x.numel();
    if (n == 0u) return r;
    if (x.type() == ValueType::COMPLEX)             keel::vmath::is_finite_mask<keel::c64>(x.complexData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::COMPLEX_SINGLE) keel::vmath::is_finite_mask<keel::c32>(x.complexSingleData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::DOUBLE)         keel::vmath::is_finite_mask<keel::f64>(x.doubleData(), r.logicalDataMut(), n);
    else if (x.type() == ValueType::SINGLE)         keel::vmath::is_finite_mask<keel::f32>(x.singleData(), r.logicalDataMut(), n);
    else keel::mem_set(r.logicalDataMut(), 1, n);
    return r;
}

Value ismissing(const Value &x, keel::Allocator *mr)
{
    return ismissing(x, Value(), mr);
}

Value ismissing(const Value &x, const Value &indicator, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    auto r = createLike(x, ValueType::LOGICAL, p);
    const keel::usize n = x.numel();
    if (n == 0u) return r;

    keel::u8 *out = r.logicalDataMut();
    keel::ArenaTemp scratch = keel::get_scratch(p);
    const bool have_ind = (!indicator.isEmpty());
    keel::Array<keel::f64> ind_vals(scratch.allocator());
    if (have_ind) {
        ind_vals.reserve(indicator.numel());
        const keel::ArrayRef<keel::f64> iv = indicator.viewDouble(scratch);
        for (keel::f64 v : iv) ind_vals.push_back(v);
    }
    const bool float_class = typeHasMissing(x.type());
    if (!have_ind) {
        if (float_class) {
            if (x.type() == ValueType::DOUBLE) keel::vmath::is_nan_mask<keel::f64>(x.doubleData(), out, n);
            else keel::vmath::is_nan_mask<keel::f32>(x.singleData(), out, n);
        } else {
            keel::fill(out, out + n, keel::u8{0u});
        }
        return r;
    }
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    for (keel::usize i = 0u; i < n; ++i) {
        const keel::f64 xi = xv[i];
        const bool xi_nan = keel::is_nan(xi);
        bool tf = false;
        for (keel::f64 v : ind_vals) {
            if (keel::is_nan(v)) { if (xi_nan) { tf = true; break; } }
            else if (xi == v) { tf = true; break; }
        }
        out[i] = tf ? 1u : 0u;
    }
    return r;
}

Value standardizeMissing(const Value &x, const Value &indicator, keel::Allocator *mr)
{
    return x.standardizeMissing(indicator, mr);
}

Value anymissing(const Value &x, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    const keel::usize n = x.numel();
    if (n == 0u || !typeHasMissing(x.type()))
        return Value::logicalScalar(false, p);
    if (x.type() == ValueType::DOUBLE) {
        const keel::f64 *src = x.doubleData();
        for (keel::usize i = 0u; i < n; ++i)
            if (keel::is_nan(src[i])) return Value::logicalScalar(true, p);
    } else {
        const keel::f32 *src = x.singleData();
        for (keel::usize i = 0u; i < n; ++i)
            if (keel::is_nan(src[i])) return Value::logicalScalar(true, p);
    }
    return Value::logicalScalar(false, p);
}

Value isvector(const Value &x, keel::Allocator *mr)
{
    const auto &d = x.dims();
    return Value::logicalScalar(d.ndim() <= 2 && (d.rows() == 1u || d.cols() == 1u) && x.numel() > 0u, mr);
}

Value isrow(const Value &x, keel::Allocator *mr)
{
    const auto &d = x.dims();
    return Value::logicalScalar(d.ndim() <= 2 && d.rows() == 1u, mr);
}

Value iscolumn(const Value &x, keel::Allocator *mr)
{
    const auto &d = x.dims();
    return Value::logicalScalar(d.ndim() <= 2 && d.cols() == 1u, mr);
}

Value ismatrix(const Value &x, keel::Allocator *mr)
{
    return Value::logicalScalar(x.dims().ndim() <= 2, mr);
}

Value issorted(const Value &x, const Value &mode, keel::Allocator *mr)
{
    SortMode m = SortMode::Ascend;
    if (!readSortMode(mode, m))
        throw Error("issorted: unrecognized sort mode");
    if (x.isEmpty() || x.isScalar())
        return Value::logicalScalar(true, mr);

    const auto &d = x.dims();
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> pv = x.viewDouble(scratch);
    const keel::f64 *p = pv.data();
    if (d.ndim() <= 2 && (d.rows() == 1u || d.cols() == 1u))
        return Value::logicalScalar(runSorted(p, x.numel(), m), mr);
    const keel::usize r = d.rows();
    const keel::usize restCount = x.numel() / r;
    for (keel::usize k = 0u; k < restCount; ++k)
        if (!runSorted(p + k * r, r, m)) return Value::logicalScalar(false, mr);
    return Value::logicalScalar(true, mr);
}

Value issortedrows(const Value &x, keel::Allocator *mr)
{
    if (x.isEmpty() || x.isScalar())
        return Value::logicalScalar(true, mr);
    const auto &d = x.dims();
    if (d.ndim() > 2)
        throw Error("issortedrows: input must be 2-D");
    const keel::usize R = d.rows(), C = d.cols();
    if (R < 2u) return Value::logicalScalar(true, mr);
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> pv = x.viewDouble(scratch);
    const keel::f64 *p = pv.data();
    auto getElem = [&](keel::usize row, keel::usize col) { return p[col * R + row]; };
    for (keel::usize i = 1u; i < R; ++i) {
        for (keel::usize c = 0u; c < C; ++c) {
            const keel::f64 a = getElem(i - 1u, c);
            const keel::f64 b = getElem(i, c);
            if (keel::is_nan(a) || keel::is_nan(b)) return Value::logicalScalar(false, mr);
            if (a < b) break;
            if (a > b) return Value::logicalScalar(false, mr);
        }
    }
    return Value::logicalScalar(true, mr);
}

Value isuniform(const Value &x, keel::Allocator *mr)
{
    if (x.isEmpty() || x.isScalar()) return Value::logicalScalar(true, mr);
    const keel::usize n = x.numel();
    const auto &d = x.dims();
    if (d.ndim() > 2 || (d.rows() != 1u && d.cols() != 1u))
        throw Error("isuniform: input must be a vector");
    if (n < 2u) return Value::logicalScalar(true, mr);
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> pv = x.viewDouble(scratch);
    const keel::f64 *p = pv.data();
    for (keel::usize i = 0u; i < n; ++i)
        if (!keel::is_finite(p[i])) return Value::logicalScalar(false, mr);
    const keel::f64 step = p[1] - p[0];
    keel::f64 scale = keel::abs(step);
    for (keel::usize i = 0u; i < n; ++i) scale = keel::max(scale, keel::abs(p[i]));
    const keel::f64 tol = 4.0 * keel::Limits<keel::f64>::kEpsilon * scale;
    for (keel::usize i = 1u; i < n - 1u; ++i) {
        const keel::f64 s = p[i + 1u] - p[i];
        if (keel::abs(s - step) > tol) return Value::logicalScalar(false, mr);
    }
    return Value::logicalScalar(true, mr);
}

Value allfinite(const Value &x, keel::Allocator *mr)
{
    if (x.isEmpty()) return Value::logicalScalar(true, mr);
    if (!x.isNumeric()) return Value::logicalScalar(false, mr);
    if (x.isScalar()) {
        if (x.isComplex()) {
            const auto c = x.toComplex();
            return Value::logicalScalar(keel::is_finite(c.real()) && keel::is_finite(c.imag()), mr);
        }
        if (x.type() == ValueType::DOUBLE) return Value::logicalScalar(keel::is_finite(x.toScalar()), mr);
        if (x.type() == ValueType::SINGLE) return Value::logicalScalar(keel::is_finite(x.singleData()[0]), mr);
        return Value::logicalScalar(true, mr);
    }
    if (x.type() == ValueType::COMPLEX)        return Value::logicalScalar(keel::vmath::all_finite<keel::c64>(x.complexData(), x.numel()), mr);
    if (x.type() == ValueType::COMPLEX_SINGLE) return Value::logicalScalar(keel::vmath::all_finite<keel::c32>(x.complexSingleData(), x.numel()), mr);
    if (x.type() == ValueType::DOUBLE)         return Value::logicalScalar(keel::vmath::all_finite<keel::f64>(x.doubleData(), x.numel()), mr);
    if (x.type() == ValueType::SINGLE)         return Value::logicalScalar(keel::vmath::all_finite<keel::f32>(x.singleData(), x.numel()), mr);
    return Value::logicalScalar(true, mr);
}

Value anynan(const Value &x, keel::Allocator *mr)
{
    if (x.isEmpty() || !x.isNumeric()) return Value::logicalScalar(false, mr);
    if (x.isScalar()) {
        if (x.isComplex()) {
            const auto c = x.toComplex();
            return Value::logicalScalar(keel::is_nan(c.real()) || keel::is_nan(c.imag()), mr);
        }
        if (x.type() == ValueType::DOUBLE) return Value::logicalScalar(keel::is_nan(x.toScalar()), mr);
        if (x.type() == ValueType::SINGLE) return Value::logicalScalar(keel::is_nan(x.singleData()[0]), mr);
        return Value::logicalScalar(false, mr);
    }
    if (x.type() == ValueType::COMPLEX)        return Value::logicalScalar(keel::vmath::any_nan<keel::c64>(x.complexData(), x.numel()), mr);
    if (x.type() == ValueType::COMPLEX_SINGLE) return Value::logicalScalar(keel::vmath::any_nan<keel::c32>(x.complexSingleData(), x.numel()), mr);
    if (x.type() == ValueType::DOUBLE)         return Value::logicalScalar(keel::vmath::any_nan<keel::f64>(x.doubleData(), x.numel()), mr);
    if (x.type() == ValueType::SINGLE)         return Value::logicalScalar(keel::vmath::any_nan<keel::f32>(x.singleData(), x.numel()), mr);
    return Value::logicalScalar(false, mr);
}

Value classOf(const Value &x, keel::Allocator *mr)
{
    if (x.isObject())
        return Value::fromString(x.objectClassNameRef(), mr);
    return Value::fromString(mtypeName(x.type()), mr);
}

} // namespace numkit::sys
