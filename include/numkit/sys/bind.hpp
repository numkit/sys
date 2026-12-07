// include/numkit/sys/bind.hpp
//
// Compile-time stateless BuiltinFn adapters binding clean C++ Value functions
// directly into PluginContext::registerFunctions without *_reg.cpp wrappers or lambdas.
#pragma once

#include <numkit/sys/plugin.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/value.hpp>

#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>

namespace numkit::sys {

// C++20 structural string literal wrapper usable as a non-type template parameter.
template <keel::usize N>
struct FixedName
{
    char data[N]{};

    consteval FixedName(const char (&lit)[N]) noexcept
    {
        for (keel::usize i = 0u; i < N; ++i)
            data[i] = lit[i];
    }

    [[nodiscard]] constexpr const char *c_str() const noexcept { return data; }
    [[nodiscard]] constexpr keel::StringRef ref() const noexcept
    {
        return keel::StringRef(data, N > 0u ? (N - 1u) : 0u);
    }
};

namespace detail {

inline constexpr keel::usize kAutoArity = ~keel::usize{0u};

template <keel::usize... Is>
struct IdxSeq {};

template <keel::usize N, keel::usize... Is>
struct MakeIdxSeqImpl : MakeIdxSeqImpl<N - 1u, N - 1u, Is...> {};

template <keel::usize... Is>
struct MakeIdxSeqImpl<0u, Is...>
{
    using Type = IdxSeq<Is...>;
};

template <keel::usize N>
using MakeIdxSeq = typename MakeIdxSeqImpl<N>::Type;

template <keel::usize I, typename... Ts>
struct SafeTypeAt
{
    using Type = void;
};

template <typename Head, typename... Tail>
struct SafeTypeAt<0u, Head, Tail...>
{
    using Type = Head;
};

template <keel::usize I, typename Head, typename... Tail>
    requires (I > 0u && I <= sizeof...(Tail))
struct SafeTypeAt<I, Head, Tail...>
{
    using Type = typename SafeTypeAt<I - 1u, Tail...>::Type;
};

inline const Value &argOrUnset(keel::ArrayRef<Value> args, keel::usize idx) noexcept
{
    static const Value kUnset{};
    return (idx < args.size()) ? args[idx] : kUnset;
}

template <keel::usize Start, keel::usize Count, typename... Ts>
struct CheckValueRange
{
    static constexpr bool kValue = true;
};

template <keel::usize Start, keel::usize Count, typename Head, typename... Tail>
    requires (Start > 0u)
struct CheckValueRange<Start, Count, Head, Tail...>
{
    static constexpr bool kValue = CheckValueRange<Start - 1u, Count, Tail...>::kValue;
};

template <keel::usize Count, typename Head, typename... Tail>
    requires (Count > 0u)
struct CheckValueRange<0u, Count, Head, Tail...>
{
    static constexpr bool kValue =
        keel::IsSame<Head, const Value &> && CheckValueRange<0u, Count - 1u, Tail...>::kValue;
};

template <typename FnPtr>
struct FnTraits;

template <typename R, typename... Args>
struct FnTraits<R (*)(Args...)>
{
    static constexpr keel::usize kTotalArgs = sizeof...(Args);
    static_assert(kTotalArgs >= 1u, "Bound function must accept trailing keel::Allocator *");

    using ReturnType = R;
    static_assert(keel::IsSame<R, Value> || keel::IsSame<R, void>,
                  "Bound function must return Value or void");

    using LastArg = typename SafeTypeAt<kTotalArgs - 1u, Args...>::Type;
    static_assert(keel::IsSame<LastArg, keel::Allocator *>,
                  "Last parameter of bound function must be keel::Allocator *");

    using FirstArg = typename SafeTypeAt<0u, Args...>::Type;
    static constexpr bool kHasMultiOut =
        keel::IsSame<FirstArg, keel::MutArrayRef<Value>>;
    static_assert(!kHasMultiOut || keel::IsSame<R, void>,
                  "Multi-output MutArrayRef<Value> overload must return void");

    static constexpr keel::usize kOutPrefix = kHasMultiOut ? 1u : 0u;

    using CtxCand = typename SafeTypeAt<(kTotalArgs >= 2u ? kTotalArgs - 2u : 0u), Args...>::Type;
    static constexpr bool kHasFs =
        (kTotalArgs >= 2u + kOutPrefix) && keel::IsSame<CtxCand, const FsContext *>;
    static constexpr bool kHasRng =
        (kTotalArgs >= 2u + kOutPrefix) && keel::IsSame<CtxCand, ops::RngContext *>;
    static constexpr keel::usize kCtxCount = (kHasFs || kHasRng) ? 1u : 0u;

    static constexpr keel::usize kOptsIdx =
        (kTotalArgs > 1u + kCtxCount + kOutPrefix) ? (kTotalArgs - 2u - kCtxCount) : 0u;
    using OptsCand = typename SafeTypeAt<kOptsIdx, Args...>::Type;
    static constexpr bool kHasOpts =
        (kTotalArgs >= 2u + kCtxCount + kOutPrefix)
        && keel::IsSame<OptsCand, keel::ArrayRef<Value>>;
    static constexpr keel::usize kOptsCount = kHasOpts ? 1u : 0u;

    static constexpr keel::usize kFixedArity =
        kTotalArgs - 1u - kCtxCount - kOptsCount - kOutPrefix;

    static_assert(CheckValueRange<kOutPrefix, kFixedArity, Args...>::kValue,
                  "Positional Value parameters must be const Value &");
};

template <auto Fn, typename Traits, keel::usize... Is>
void invokeBound(keel::ArrayRef<Value> args,
                 keel::usize nargout,
                 keel::MutArrayRef<Value> outs,
                 CallContext &ctx,
                 IdxSeq<Is...>)
{
    keel::Allocator *mr = ctx.engine ? ctx.engine->allocator() : nullptr;
    const FsContext *fs = (Traits::kHasFs && ctx.engine) ? ctx.engine->fsContextPtr() : nullptr;
    ops::RngContext *rng = (Traits::kHasRng && ctx.engine) ? &ctx.engine->rng() : nullptr;
    const keel::ArrayRef<Value> opts =
        (Traits::kHasOpts && args.size() > Traits::kFixedArity)
            ? args.slice(Traits::kFixedArity)
            : keel::ArrayRef<Value>{};

    if constexpr (Traits::kHasMultiOut) {
        const keel::usize want = (nargout == 0u) ? 1u : nargout;
        const keel::usize count = keel::min(want, outs.size());
        keel::MutArrayRef<Value> outSlice(outs.data(), count);
        if constexpr (Traits::kHasOpts) {
            if constexpr (Traits::kHasFs)
                Fn(outSlice, argOrUnset(args, Is)..., opts, fs, mr);
            else if constexpr (Traits::kHasRng)
                Fn(outSlice, argOrUnset(args, Is)..., opts, rng, mr);
            else
                Fn(outSlice, argOrUnset(args, Is)..., opts, mr);
        } else {
            if constexpr (Traits::kHasFs)
                Fn(outSlice, argOrUnset(args, Is)..., fs, mr);
            else if constexpr (Traits::kHasRng)
                Fn(outSlice, argOrUnset(args, Is)..., rng, mr);
            else
                Fn(outSlice, argOrUnset(args, Is)..., mr);
        }
    } else if constexpr (keel::IsSame<typename Traits::ReturnType, Value>) {
        Value result;
        if constexpr (Traits::kHasOpts) {
            if constexpr (Traits::kHasFs)
                result = Fn(argOrUnset(args, Is)..., opts, fs, mr);
            else if constexpr (Traits::kHasRng)
                result = Fn(argOrUnset(args, Is)..., opts, rng, mr);
            else
                result = Fn(argOrUnset(args, Is)..., opts, mr);
        } else {
            if constexpr (Traits::kHasFs)
                result = Fn(argOrUnset(args, Is)..., fs, mr);
            else if constexpr (Traits::kHasRng)
                result = Fn(argOrUnset(args, Is)..., rng, mr);
            else
                result = Fn(argOrUnset(args, Is)..., mr);
        }
        if (!outs.empty())
            outs[0] = keel::move(result);
    } else {
        if constexpr (Traits::kHasOpts) {
            if constexpr (Traits::kHasFs)
                Fn(argOrUnset(args, Is)..., opts, fs, mr);
            else if constexpr (Traits::kHasRng)
                Fn(argOrUnset(args, Is)..., opts, rng, mr);
            else
                Fn(argOrUnset(args, Is)..., opts, mr);
        } else {
            if constexpr (Traits::kHasFs)
                Fn(argOrUnset(args, Is)..., fs, mr);
            else if constexpr (Traits::kHasRng)
                Fn(argOrUnset(args, Is)..., rng, mr);
            else
                Fn(argOrUnset(args, Is)..., mr);
        }
    }
}

template <keel::usize MaxArgs, bool HasFs, bool HasOpts>
struct MultiFnType;

template <> struct MultiFnType<0u, false, false> { using Type = void (*)(keel::MutArrayRef<Value>, keel::Allocator *); };
template <> struct MultiFnType<1u, false, false> { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, keel::Allocator *); };
template <> struct MultiFnType<2u, false, false> { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, keel::Allocator *); };
template <> struct MultiFnType<3u, false, false> { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, const Value &, keel::Allocator *); };
template <> struct MultiFnType<4u, false, false> { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, const Value &, const Value &, keel::Allocator *); };

template <> struct MultiFnType<1u, true, false>  { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const FsContext *, keel::Allocator *); };
template <> struct MultiFnType<2u, true, false>  { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, const FsContext *, keel::Allocator *); };
template <> struct MultiFnType<3u, true, false>  { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, const Value &, const FsContext *, keel::Allocator *); };

template <> struct MultiFnType<1u, false, true>  { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, keel::ArrayRef<Value>, keel::Allocator *); };
template <> struct MultiFnType<2u, false, true>  { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, keel::ArrayRef<Value>, keel::Allocator *); };
template <> struct MultiFnType<3u, false, true>  { using Type = void (*)(keel::MutArrayRef<Value>, const Value &, const Value &, const Value &, keel::ArrayRef<Value>, keel::Allocator *); };

} // namespace detail

template <auto Fn,
          FixedName Name,
          keel::usize MinArgs = detail::kAutoArity,
          keel::usize MaxOuts = detail::kAutoArity>
void bind(keel::ArrayRef<Value> args,
          keel::usize nargout,
          keel::MutArrayRef<Value> outs,
          CallContext &ctx)
{
    using Traits = detail::FnTraits<decltype(Fn)>;
    constexpr keel::usize kMin =
        (MinArgs == detail::kAutoArity) ? Traits::kFixedArity : MinArgs;
    constexpr keel::usize kMaxOuts =
        (MaxOuts != detail::kAutoArity)
            ? MaxOuts
            : ((keel::IsSame<typename Traits::ReturnType, void> && !Traits::kHasMultiOut) ? 0u : 1u);

    if constexpr (Traits::kHasOpts) {
        argcheck::checkNargin(args.size(), kMin, Name.ref());
    } else {
        argcheck::checkNargin(args.size(), kMin, Traits::kFixedArity, Name.ref());
    }
    argcheck::checkNargout(nargout, kMaxOuts, Name.ref());

    detail::invokeBound<Fn, Traits>(
        args, nargout, outs, ctx, detail::MakeIdxSeq<Traits::kFixedArity>{});
}

template <FixedName Name,
          keel::usize MinArgs,
          keel::usize MaxArgs,
          keel::usize MaxOuts,
          typename detail::MultiFnType<MaxArgs, false, false>::Type Fn>
void bindMulti(keel::ArrayRef<Value> args,
               keel::usize nargout,
               keel::MutArrayRef<Value> outs,
               CallContext &ctx)
{
    bind<Fn, Name, MinArgs, MaxOuts>(args, nargout, outs, ctx);
}

template <FixedName Name,
          keel::usize MinArgs,
          keel::usize MaxArgs,
          keel::usize MaxOuts,
          typename detail::MultiFnType<MaxArgs, true, false>::Type Fn>
void bindMultiFs(keel::ArrayRef<Value> args,
                 keel::usize nargout,
                 keel::MutArrayRef<Value> outs,
                 CallContext &ctx)
{
    bind<Fn, Name, MinArgs, MaxOuts>(args, nargout, outs, ctx);
}

template <FixedName Name,
          keel::usize FixedArgs,
          keel::usize MaxOuts,
          typename detail::MultiFnType<FixedArgs, false, true>::Type Fn>
void bindMultiOpts(keel::ArrayRef<Value> args,
                   keel::usize nargout,
                   keel::MutArrayRef<Value> outs,
                   CallContext &ctx)
{
    bind<Fn, Name, FixedArgs, MaxOuts>(args, nargout, outs, ctx);
}

} // namespace numkit::sys
