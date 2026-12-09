// src/ops_unary.cpp
//
// Unary operators (-, +, ~), 2-D transpose/ctranspose, and idivide.

#include <keel/arena.h>
#include <keel/bits.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/string.h>
#include <keel/tensor_layout.h>
#include <keel/vmath.h>

#include <numkit/sys/datatypes.hpp>
#include <numkit/sys/elfun.hpp>
#include <numkit/sys/ops.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>
#include <numkit/value/value_type.hpp>

namespace numkit::sys {
namespace {

Value transpose2DImpl(const Value &x, const char *fnName, keel::Allocator *p)
{
    if (x.dims().is3D() || x.dims().ndim() > 3)
        throw Error("transpose is not defined for N-D arrays",
                    0, 0, fnName, "", "numkit:transpose:3DInput");
    const keel::usize rows = x.dims().rows(), cols = x.dims().cols();
    const ValueType t = x.type();

    if (t == ValueType::COMPLEX && x.isScalar())
        return Value::complexScalar(x.toComplex(), p);
    if (t == ValueType::COMPLEX_SINGLE && x.isScalar())
        return Value::complexSingleScalar(x.toComplexSingle(), p);

    if (t == ValueType::CELL) {
        auto r = Value::cell(cols, rows, p);
        for (keel::usize i = 0u; i < rows; ++i)
            for (keel::usize j = 0u; j < cols; ++j)
                r.cellAt(i * cols + j) = x.cellAt(j * rows + i);
        return r;
    }
    if (t == ValueType::OBJECT)
        return x.objectTranspose(p);
    if (t == ValueType::STRING) {
        if (x.isScalar())
            return x;
        auto r = Value::stringArray(cols, rows, p);
        for (keel::usize i = 0u; i < rows; ++i)
            for (keel::usize j = 0u; j < cols; ++j)
                r.stringElemSet(i * cols + j, x.stringElem(j * rows + i));
        return r;
    }
    if (t == ValueType::STRUCT) {
        if (!x.isStructArray())
            return x;
        auto r = Value::structArray(cols, rows, p);
        for (const auto &fn : x.fieldNamesInOrder())
            r.setFieldAll(fn, Value());
        for (keel::usize i = 0u; i < rows; ++i)
            for (keel::usize j = 0u; j < cols; ++j)
                for (auto entry : x.structArrayElem(j * rows + i))
                    r.setField(i * cols + j, entry.key, entry.value);
        return r;
    }
    if (t == ValueType::FUNC_HANDLE)
        throw Error("Transpose not supported for this type",
                    0, 0, fnName, "", "numkit:transpose:unsupportedType");
    if (t == ValueType::DOUBLE && x.isScalar())
        return Value::scalar(x.toScalar(), p);

    const keel::usize es = elementSize(t);
    auto r = Value::matrixUninit(cols, rows, t, p);
    if (rows > 0u && cols > 0u)
        keel::transpose_bytes_2d(x.rawData(), r.rawDataMut(), rows, cols, es);
    return r;
}

} // namespace

Value uminus(const Value &x, keel::Allocator *mr)
{
    keel::Allocator *p = mr;
    if (x.isEmpty()) {
        ValueType outType = (x.isChar() || x.isLogical()) ? ValueType::DOUBLE : x.type();
        return createLike(x, outType, p);
    }
    if (x.isComplex())
        return unaryComplex(x, [](keel::c64 v) { return -v; }, p);
    if (x.type() == ValueType::DOUBLE)
        return unaryDouble(x, [](keel::f64 v) { return -v; }, p);
    if (x.type() == ValueType::SINGLE)
        return unaryTyped<keel::f32>(x, ValueType::SINGLE, [](keel::f32 v) { return -v; }, p);
    if (isIntegerType(x.type())) {
        switch (x.type()) {
        case ValueType::INT8:   return unaryTyped<keel::i8>(x, x.type(),  [](keel::i8 v)   { return keel::sat_neg(v); }, p);
        case ValueType::INT16:  return unaryTyped<keel::i16>(x, x.type(), [](keel::i16 v)  { return keel::sat_neg(v); }, p);
        case ValueType::INT32:  return unaryTyped<keel::i32>(x, x.type(), [](keel::i32 v)  { return keel::sat_neg(v); }, p);
        case ValueType::INT64:  return unaryTyped<keel::i64>(x, x.type(), [](keel::i64 v)  { return keel::sat_neg(v); }, p);
        case ValueType::UINT8:  return unaryTyped<keel::u8>(x, x.type(), [](keel::u8)    { return keel::u8(0); },    p);
        case ValueType::UINT16: return unaryTyped<keel::u16>(x, x.type(),[](keel::u16)   { return keel::u16(0); },   p);
        case ValueType::UINT32: return unaryTyped<keel::u32>(x, x.type(),[](keel::u32)   { return keel::u32(0); },   p);
        case ValueType::UINT64: return unaryTyped<keel::u64>(x, x.type(),[](keel::u64)   { return keel::u64(0); },   p);
        default: break;
        }
    }
    throw Error("Unsupported unary -", 0, 0, "uminus", "", "numkit:uminus:unsupportedTypes");
}

Value uplus(const Value &x, keel::Allocator *)
{
    return x;
}

Value logical_not(const Value &x, keel::Allocator *mr)
{
    auto nanErr = [] {
        throw Error("NaN values cannot be converted to logicals.");
    };
    keel::Allocator *p = mr;
    if (x.isLogical()) {
        if (x.isScalar())
            return Value::logicalScalar(!x.toBool(), p);
        auto r = createLike(x, ValueType::LOGICAL, p);
        const keel::u8 *src = x.logicalData();
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < x.numel(); ++i)
            dst[i] = src[i] ? 0u : 1u;
        return r;
    }
    if (x.type() == ValueType::DOUBLE) {
        if (x.isScalar()) {
            const keel::f64 v = x.toScalar();
            if (keel::is_nan(v)) nanErr();
            return Value::logicalScalar(v == 0.0, p);
        }
        auto r = createLike(x, ValueType::LOGICAL, p);
        const keel::f64 *src = x.doubleData();
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            if (keel::is_nan(src[i])) nanErr();
            dst[i] = (src[i] == 0.0) ? 1u : 0u;
        }
        return r;
    }
    if (x.type() == ValueType::COMPLEX) {
        auto r = createLike(x, ValueType::LOGICAL, p);
        const keel::c64 *src = x.complexData();
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            if (keel::is_nan(src[i].real()) || keel::is_nan(src[i].imag())) nanErr();
            dst[i] = (src[i].real() == 0.0 && src[i].imag() == 0.0) ? 1u : 0u;
        }
        return r;
    }
    if (x.type() == ValueType::COMPLEX_SINGLE) {
        auto r = createLike(x, ValueType::LOGICAL, p);
        const keel::c32 *src = x.complexSingleData();
        keel::u8 *dst = r.logicalDataMut();
        for (keel::usize i = 0u; i < x.numel(); ++i) {
            if (keel::is_nan(src[i].real()) || keel::is_nan(src[i].imag())) nanErr();
            dst[i] = (src[i].real() == 0.0f && src[i].imag() == 0.0f) ? 1u : 0u;
        }
        return r;
    }
    if (x.isScalar()) {
        const keel::f64 v = x.toScalar();
        if (keel::is_nan(v)) nanErr();
        return Value::logicalScalar(v == 0.0, p);
    }
    auto r = createLike(x, ValueType::LOGICAL, p);
    keel::u8 *dst = r.logicalDataMut();
    keel::ArenaTemp scratch = keel::get_scratch(p);
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    for (keel::usize i = 0u; i < x.numel(); ++i) {
        const keel::f64 v = xv[i];
        if (keel::is_nan(v)) nanErr();
        dst[i] = (v == 0.0) ? 1u : 0u;
    }
    return r;
}

Value transposeNC(const Value &x, keel::Allocator *mr)
{
    return transpose2DImpl(x, "transpose", mr);
}

Value ctranspose(const Value &x, keel::Allocator *mr)
{
    Value r = transpose2DImpl(x, "ctranspose", mr);
    if (r.type() == ValueType::COMPLEX && r.numel() > 0u) {
        if (r.isScalar())
            return Value::complexScalar(keel::conj(r.toComplex()), mr);
        keel::vmath::conj<keel::c64>(r.complexData(), r.complexDataMut(), r.numel());
    } else if (r.type() == ValueType::COMPLEX_SINGLE && r.numel() > 0u) {
        keel::vmath::conj<keel::c32>(r.complexSingleData(), r.complexSingleDataMut(), r.numel());
    }
    return r;
}

Value idivide(const Value &a, const Value &b, keel::StringRef mode, keel::Allocator *mr)
{
    const ValueType t0 = a.type();
    const ValueType t1 = b.type();
    const bool int0 = isIntegerType(t0);
    const bool int1 = isIntegerType(t1);
    const bool dbl0 = (t0 == ValueType::DOUBLE);
    const bool dbl1 = (t1 == ValueType::DOUBLE);

    if (!int0 && !int1)
        throw Error("At least one argument must belong to an integer class.");

    ValueType resultType;
    if (int0 && int1) {
        if (t0 != t1)
            throw Error("Integers can only be combined with integers of the same class, or scalar doubles.");
        resultType = t0;
    } else if (int0) {
        if (!dbl1 || !b.isScalar())
            throw Error("Integers can only be combined with integers of the same class, or scalar doubles.");
        resultType = t0;
    } else {
        if (!dbl0 || !a.isScalar())
            throw Error("Integers can only be combined with integers of the same class, or scalar doubles.");
        resultType = t1;
    }

    const Value da = toDouble(a, mr);
    const Value db = toDouble(b, mr);
    Value q = rdivide(da, db, mr);

    if (mode.empty() || mode.equals_ignore_ascii_case("fix"))
        q = fix(q, mr);
    else if (mode.equals_ignore_ascii_case("floor"))
        q = floor(q, mr);
    else if (mode.equals_ignore_ascii_case("ceil"))
        q = ceil(q, mr);
    else if (mode.equals_ignore_ascii_case("round"))
        q = round(q, mr);
    else
        throw Error("idivide: opt must be 'fix', 'floor', 'ceil', or 'round'");

    return cast(q, mtypeName(resultType), mr);
}

Value idivide(const Value &a, const Value &b, const Value &opt, keel::Allocator *mr)
{
    keel::String mode = keel::String::from("fix");
    if (!opt.isUnset() && opt.isText())
        mode = opt.toString();
    return idivide(a, b, keel::StringRef(mode), mr);
}

} // namespace numkit::sys
