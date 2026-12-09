// include/numkit/sys/elfun_hint.hpp
//
// Output-buffer reuse overloads for unary elementary math functions.
// When `hint` points to a uniquely-owned heap Value of matching shape and
// output type, the implementation reuses its buffer in place.
#pragma once

#include <keel/memory.h>
#include <numkit/value/value.hpp>

namespace numkit::sys {

[[nodiscard]] Value sin   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cos   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value tan   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value asin  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acos  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value atan  (const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value sinh  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cosh  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value tanh  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value asinh (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acosh (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value atanh (const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value sind  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cosd  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value tand  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value asind (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acosd (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value atand (const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value sinpi (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cospi (const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value sec   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value csc   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cot   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value sech  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value csch  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value coth  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value secd  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cscd  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cotd  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value asec  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acsc  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acot  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value asech (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acsch (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acoth (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value asecd (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acscd (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value acotd (const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value deg2rad  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value rad2deg  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value wrapToPi (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value wrapTo2Pi(const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value wrapTo180(const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value wrapTo360(const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value exp     (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value expm1   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value log     (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value log2    (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value log10   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value log1p   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value sqrt    (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value cbrt    (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value pow2    (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value reallog (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value realsqrt(const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value abs    (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value sign   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value floor  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value ceil   (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value round  (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value fix    (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value subplus(const Value &x, Value *hint, keel::Allocator *mr);

[[nodiscard]] Value real (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value imag (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value conj (const Value &x, Value *hint, keel::Allocator *mr);
[[nodiscard]] Value angle(const Value &x, Value *hint, keel::Allocator *mr);

} // namespace numkit::sys
