// src/reduce_cum_opts.cpp
//
// Option-aware cumulative scans (direction, NaN policy, cummax/cummin indices).

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/complex.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <keel/tensor_layout.h>

#include <numkit/sys/coercions.hpp>
#include <numkit/sys/datafun.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/value_factory.hpp>

namespace numkit::sys {
namespace {

inline keel::i32 effectiveCumDim(const Value &v, keel::i32 dim) noexcept
{
    if (dim > 0) return dim;
    const auto &dd = v.dims();
    for (keel::i32 k = 0; k < dd.ndim(); ++k) {
        if (dd.dim(k) > 1u) return k + 1;
    }
    return 1;
}

Value flipAlongDim(const Value &src, keel::i32 dim, keel::Allocator *mr)
{
    if (src.isEmpty() || src.isScalar())
        return src;
    const keel::i32 d = (dim > 0) ? dim : firstNonSingletonDim(src);
    if (d > src.dims().ndim())
        return src;
    const keel::usize es = elementSize(src.type());
    if (es == 0u)
        return src;
    const auto ext = bnoExtentForDim(src.dims(), d);
    Value out = createLikeUninit(src, src.type(), mr);
    keel::flip_bytes_bno(src.rawData(), out.rawDataMut(), ext.B, ext.N, ext.O, es);
    return out;
}

void parseCumDirNan(keel::ArrayRef<Value> opts, const char *fn,
                    keel::i32 &dim, bool &reverse, bool &includeNan)
{
    dim = 0; reverse = false; includeNan = false;
    keel::usize i = 0u;
    if (i < opts.size() && !opts[i].isText() && !opts[i].isEmpty()) {
        dim = argcheck::dimArg(opts[i], fn);
        ++i;
    }
    while (i < opts.size()) {
        if (!opts[i].isText())
            throw Error("cummax/cummin: trailing positional must be a string flag",
                        0, 0, "cummax/cummin", "", "numkit:cum:badArg");
        keel::String s = opts[i].toString();
        s.to_ascii_lower_in_place();
        if      (s == "reverse")    reverse = true;
        else if (s == "forward")    reverse = false;
        else if (s == "omitnan")    includeNan = false;
        else if (s == "includenan") includeNan = true;
        else
            throw Error(keel::format("cummax/cummin: unknown flag '{}'", s),
                        0, 0, "cummax/cummin", "", "numkit:cum:flag");
        ++i;
    }
}

template <typename C>
void propagateNanComplexT(C *o, const C *s, keel::usize inner, keel::usize L, keel::usize outer)
{
    using Real = decltype(C{}.real());
    const Real qnan = keel::Limits<Real>::quiet_nan();
    for (keel::usize oc = 0u; oc < outer; ++oc) {
        for (keel::usize b = 0u; b < inner; ++b) {
            const keel::usize base = oc * inner * L + b;
            bool seenNaN = false;
            C fill{qnan, qnan};
            for (keel::usize k = 0u; k < L; ++k) {
                const C z = s[base + k * inner];
                if (!seenNaN && (keel::is_nan(z.real()) || keel::is_nan(z.imag()))) {
                    seenNaN = true;
                    fill = z;
                }
                if (seenNaN) o[base + k * inner] = fill;
            }
        }
    }
}

void propagateNanFromSrc(Value &out, const Value &src, keel::i32 dim1Based)
{
    const auto &dd = out.dims();
    const keel::i32 nd = dd.ndim();
    if (dim1Based < 1 || dim1Based > nd) return;
    keel::usize inner = 1u;
    for (keel::i32 i = 0; i < dim1Based - 1; ++i) inner *= dd.dim(i);
    keel::usize outer = 1u;
    for (keel::i32 i = dim1Based; i < nd; ++i) outer *= dd.dim(i);
    const keel::usize L = dd.dim(dim1Based - 1);
    const keel::f64 qnan = keel::Limits<keel::f64>::quiet_nan();

    if (out.type() == ValueType::COMPLEX_SINGLE && src.type() == ValueType::COMPLEX_SINGLE) {
        propagateNanComplexT<keel::c32>(out.complexSingleDataMut(), src.complexSingleData(), inner, L, outer);
        return;
    }
    if (out.type() == ValueType::COMPLEX && src.type() == ValueType::COMPLEX) {
        propagateNanComplexT<keel::c64>(out.complexDataMut(), src.complexData(), inner, L, outer);
        return;
    }
    if (out.type() != ValueType::DOUBLE) return;
    keel::ArenaTemp scratch = keel::get_scratch();
    const keel::ArrayRef<keel::f64> sv = src.viewDouble(scratch);
    keel::f64 *o = out.doubleDataMut();
    for (keel::usize oc = 0u; oc < outer; ++oc) {
        for (keel::usize b = 0u; b < inner; ++b) {
            const keel::usize base = oc * inner * L + b;
            bool seenNaN = false;
            for (keel::usize k = 0u; k < L; ++k) {
                if (!seenNaN && keel::is_nan(sv[base + k * inner])) seenNaN = true;
                if (seenNaN) o[base + k * inner] = qnan;
            }
        }
    }
}

template <bool IsMax>
Value computeCumExtremaIndices(const Value &x, keel::i32 effDim, bool reverse,
                               bool includeNan, keel::Allocator *mr)
{
    if (x.numel() == 0u)
        return Value::forDims(x.dims(), ValueType::DOUBLE, mr);

    Value idx = Value::forDimsUninit(x.dims(), ValueType::DOUBLE, mr);
    keel::f64 *id = idx.doubleDataMut();
    if (effDim > x.dims().ndim()) {
        keel::fill_n(id, x.numel(), 1.0);
        return idx;
    }

    const auto ext = bnoExtentForDim(x.dims(), effDim);
    const keel::usize B = ext.B, L = ext.N, O = ext.O;

    if (x.isComplex()) {
        keel::ArenaTemp scratch = keel::get_scratch(mr);
        const keel::ArrayRef<keel::c64> cxv = x.viewComplex(scratch);
        const keel::c64 *cd = cxv.data();
        auto isCNaN = [](keel::c64 z) noexcept { return keel::is_nan(z.real()) || keel::is_nan(z.imag()); };
        auto isBetter = [](keel::c64 cand, keel::c64 best) noexcept {
            return IsMax ? complexMagAngleLess(best, cand) : complexMagAngleLess(cand, best);
        };
        for (keel::usize oc = 0u; oc < O; ++oc) {
            for (keel::usize b = 0u; b < B; ++b) {
                const keel::usize base = oc * B * L + b;
                keel::c64 best{};
                keel::f64 bestIdx = 1.0;
                bool seenNonNan = false, seenNan = false;
                for (keel::usize step = 0u; step < L; ++step) {
                    const keel::usize k = reverse ? (L - 1u - step) : step;
                    const keel::f64 pos1 = keel::as<keel::f64>(k + 1u);
                    const keel::c64 z = cd[base + k * B];
                    const bool zNan = isCNaN(z);
                    if (step == 0u) {
                        best = z; bestIdx = pos1; seenNonNan = !zNan; seenNan = zNan;
                    } else if (includeNan) {
                        if (!seenNan) {
                            if (zNan) { seenNan = true; bestIdx = pos1; }
                            else if (isBetter(z, best)) { best = z; bestIdx = pos1; }
                        }
                    } else if (!zNan && (!seenNonNan || isBetter(z, best))) {
                        best = z; bestIdx = pos1; seenNonNan = true;
                    }
                    id[base + k * B] = bestIdx;
                }
            }
        }
        return idx;
    }

    keel::ArenaTemp scratch = keel::get_scratch(mr);
    const keel::ArrayRef<keel::f64> xv = x.viewDouble(scratch);
    for (keel::usize oc = 0u; oc < O; ++oc) {
        for (keel::usize b = 0u; b < B; ++b) {
            const keel::usize base = oc * B * L + b;
            keel::f64 best = 0.0, bestIdx = 1.0;
            bool seenNonNan = false, seenNan = false;
            for (keel::usize step = 0u; step < L; ++step) {
                const keel::usize k = reverse ? (L - 1u - step) : step;
                const keel::f64 pos1 = keel::as<keel::f64>(k + 1u);
                const keel::f64 v = xv[base + k * B];
                const bool vNan = keel::is_nan(v);
                if (step == 0u) {
                    best = v; bestIdx = pos1; seenNonNan = !vNan; seenNan = vNan;
                } else if (includeNan) {
                    if (!seenNan) {
                        if (vNan) { seenNan = true; bestIdx = pos1; }
                        else if (IsMax ? (v > best) : (v < best)) { best = v; bestIdx = pos1; }
                    }
                } else if (!vNan && (!seenNonNan || (IsMax ? (v > best) : (v < best)))) {
                    best = v; bestIdx = pos1; seenNonNan = true;
                }
                id[base + k * B] = bestIdx;
            }
        }
    }
    return idx;
}

template <bool IsMax>
void cumExtremaOptsImpl(const Value &x, keel::ArrayRef<Value> opts,
                        keel::MutArrayRef<Value> outs, const char *fn, keel::Allocator *mr)
{
    if (opts.size() > 3u) argcheck::checkNargin(1u + opts.size(), 1u, 4u, fn);
    keel::i32 dim = 0;
    bool reverse = false, includeNan = false;
    parseCumDirNan(opts, fn, dim, reverse, includeNan);

    Value src = x;
    if (reverse) src = flipAlongDim(src, dim, mr);
    Value out = IsMax ? cummax(src, dim, mr) : cummin(src, dim, mr);
    const keel::i32 effDim = effectiveCumDim(out, dim);
    if (includeNan) propagateNanFromSrc(out, src, effDim);
    if (reverse) out = flipAlongDim(out, effDim, mr);

    out = narrowComplex(keel::move(out), mr);
    if (!outs.empty()) outs[0] = keel::move(out);
    if (outs.size() > 1u)
        outs[1] = computeCumExtremaIndices<IsMax>(x, effectiveCumDim(x, dim), reverse, includeNan, mr);
}

Value cumScanOptsImpl(const Value &x, keel::ArrayRef<Value> opts, bool isProd,
                      const char *fn, keel::Allocator *mr)
{
    if (opts.size() > 3u) argcheck::checkNargin(1u + opts.size(), 1u, 4u, fn);
    keel::i32 dim = 0;
    bool reverse = false, omitnan = false;
    keel::usize i = 0u;
    if (i < opts.size() && !opts[i].isEmpty() && !opts[i].isText()) {
        dim = argcheck::dimArg(opts[i], fn);
        ++i;
    }
    for (; i < opts.size(); ++i) {
        if (!opts[i].isText()) continue;
        keel::String s = opts[i].toString();
        s.to_ascii_lower_in_place();
        if      (s == "reverse")    reverse = true;
        else if (s == "forward")    reverse = false;
        else if (s == "omitnan")    omitnan = true;
        else if (s == "includenan") omitnan = false;
    }
    const keel::i32 effDim = effectiveCumDim(x, dim);
    Value src = x;
    if (omitnan && src.type() == ValueType::DOUBLE) {
        const keel::f64 id = isProd ? 1.0 : 0.0;
        keel::f64 *d = src.doubleDataMut();
        for (keel::usize k = 0u; k < src.numel(); ++k)
            if (keel::is_nan(d[k])) d[k] = id;
    }
    if (reverse) src = flipAlongDim(src, effDim, mr);
    Value out = isProd ? cumprod(src, effDim, mr) : cumsum(src, effDim, mr);
    if (reverse) out = flipAlongDim(out, effDim, mr);
    return narrowComplex(keel::move(out), mr);
}

} // namespace

Value cumsum(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return cumScanOptsImpl(x, opts, false, "cumsum", mr);
}

Value cumprod(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr)
{
    return cumScanOptsImpl(x, opts, true, "cumprod", mr);
}

void cummax(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    cumExtremaOptsImpl<true>(x, opts, outs, "cummax", mr);
}

void cummin(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr)
{
    cumExtremaOptsImpl<false>(x, opts, outs, "cummin", mr);
}

} // namespace numkit::sys
