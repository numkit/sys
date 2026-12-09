// include/numkit/sys/datatypes.hpp
//
// L0 type conversions, predicates, numeric limits, and deep equality over `numkit::Value`.
#pragma once

#include <keel/memory.h>
#include <keel/ref.h>

#include <numkit/value/value.hpp>

namespace numkit::sys {

// ── Numeric & Text Constructors / Casts ──────────────────────────────────
[[nodiscard]] Value toDouble(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value single(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value int8(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value int16(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value int32(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value int64(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value uint8(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value uint16(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value uint32(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value uint64(const Value &x = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value logical(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value toChar(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value toString(const Value &x, keel::Allocator *mr = nullptr);

[[nodiscard]] Value cast(const Value &v, keel::StringRef targetType, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cast(const Value &v, const Value &targetOrLike, const Value &proto = Value{}, keel::Allocator *mr = nullptr);
[[nodiscard]] Value swapbytes(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value typecast(const Value &x, keel::StringRef datatype, keel::Allocator *mr = nullptr);
[[nodiscard]] Value typecast(const Value &x, const Value &datatype, keel::Allocator *mr = nullptr);

// ── Type, Shape, Missing, Order & Float Predicates ───────────────────────
[[nodiscard]] Value iscell(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isstruct(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isnumeric(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isfloat(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isinteger(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value islogical(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ischar(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isstring(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value issingle(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value issparse(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isempty(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isscalar(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isvector(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isrow(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value iscolumn(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ismatrix(const Value &v, keel::Allocator *mr = nullptr);

[[nodiscard]] Value isnan(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isinf(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isfinite(const Value &v, keel::Allocator *mr = nullptr);
[[nodiscard]] Value allfinite(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value anynan(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ismissing(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value ismissing(const Value &x, const Value &indicator, keel::Allocator *mr = nullptr);
[[nodiscard]] Value standardizeMissing(const Value &x, const Value &indicator, keel::Allocator *mr = nullptr);
[[nodiscard]] Value anymissing(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value issorted(const Value &x, const Value &mode = Value::Empty, keel::Allocator *mr = nullptr);
[[nodiscard]] Value issortedrows(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isuniform(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value classOf(const Value &x, keel::Allocator *mr = nullptr);

// ── Deep Equality ────────────────────────────────────────────────────────
[[nodiscard]] bool valuesEqual(const Value &a, const Value &b, bool nanEqual = false, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isequal(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isequal(keel::ArrayRef<Value> args, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isequaln(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
[[nodiscard]] Value isequaln(keel::ArrayRef<Value> args, keel::Allocator *mr = nullptr);

// ── Numeric Limits ───────────────────────────────────────────────────────
[[nodiscard]] Value eps(keel::Allocator *mr = nullptr);
[[nodiscard]] Value eps(keel::StringRef className, keel::Allocator *mr = nullptr);
[[nodiscard]] Value eps(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value epsEntry(const Value &x = Value{}, keel::Allocator *mr = nullptr);

[[nodiscard]] Value realmin(keel::StringRef className = "double", keel::Allocator *mr = nullptr);
[[nodiscard]] Value realmin(const Value &t, keel::Allocator *mr = nullptr);
[[nodiscard]] Value realmax(keel::StringRef className = "double", keel::Allocator *mr = nullptr);
[[nodiscard]] Value realmax(const Value &t, keel::Allocator *mr = nullptr);
[[nodiscard]] Value intmin(keel::StringRef className = "int32", keel::Allocator *mr = nullptr);
[[nodiscard]] Value intmin(const Value &t, keel::Allocator *mr = nullptr);
[[nodiscard]] Value intmax(keel::StringRef className = "int32", keel::Allocator *mr = nullptr);
[[nodiscard]] Value intmax(const Value &t, keel::Allocator *mr = nullptr);
[[nodiscard]] Value flintmax(keel::StringRef className = "double", keel::Allocator *mr = nullptr);
[[nodiscard]] Value flintmax(const Value &t, keel::Allocator *mr = nullptr);

} // namespace numkit::sys
