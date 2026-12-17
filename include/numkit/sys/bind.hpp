// include/numkit/sys/bind.hpp
//
// Compile-time stateless BuiltinFn adapters and constexpr BuiltinEntry builders
// binding clean C++ Value functions directly into PluginContext::registerFunctions
// without *_reg.cpp wrappers, duplicating function names, or capturing lambdas.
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

    [[nodiscard]] constexpr keel::StringRef ref() const noexcept
    {
        return keel::StringRef(data, N > 0u ? (N - 1u) : 0u);
    }
};

enum class CtxKind : keel::u8 { None = 0u, Fs, Rng, Plugin };

namespace detail {

inline constexpr keel::usize kAutoArity = keel::Limits<keel::usize>::kMax;

template <FixedName Name>
inline constexpr FixedName kNameStorage = Name;

template <keel::usize... Is> struct IdxSeq {};
template <keel::usize N, keel::usize... Is> struct MakeIdxSeqImpl : MakeIdxSeqImpl<N - 1u, N - 1u, Is...> {};
template <keel::usize... Is> struct MakeIdxSeqImpl<0u, Is...> { using Type = IdxSeq<Is...>; };
template <keel::usize N> using MakeIdxSeq = typename MakeIdxSeqImpl<N>::Type;
template <keel::usize> using ValueArgT = const Value &;

template <keel::usize I, typename... Ts> struct SafeTypeAt { using Type = void; };
template <typename Head, typename... Tail> struct SafeTypeAt<0u, Head, Tail...> { using Type = Head; };
template <keel::usize I, typename Head, typename... Tail>
    requires (I > 0u && I <= sizeof...(Tail))
struct SafeTypeAt<I, Head, Tail...> { using Type = typename SafeTypeAt<I - 1u, Tail...>::Type; };

inline const Value &argOrUnset(keel::ArrayRef<Value> args, keel::usize idx) noexcept
{
    static const Value kUnset{};
    return (idx < args.size()) ? args[idx] : kUnset;
}

template <keel::usize Start, keel::usize Count, typename... Ts>
struct CheckValueRange { static constexpr bool kValue = true; };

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

    using PenultCand = typename SafeTypeAt<(kTotalArgs >= 2u ? kTotalArgs - 2u : 0u), Args...>::Type;
    static constexpr bool kHasMultiOut = (kTotalArgs >= 2u) && keel::IsSame<PenultCand, keel::MutArrayRef<Value>>;
    static_assert(!kHasMultiOut || keel::IsSame<R, void>,
                  "Multi-output MutArrayRef<Value> overload must return void");

    static constexpr keel::usize kOutSuffix = kHasMultiOut ? 1u : 0u;
    static constexpr keel::usize kCtxIdx = (kTotalArgs >= 2u + kOutSuffix) ? (kTotalArgs - 2u - kOutSuffix) : 0u;
    using CtxCand = typename SafeTypeAt<kCtxIdx, Args...>::Type;
    static constexpr bool kHasFs = (kTotalArgs >= 2u + kOutSuffix) && keel::IsSame<CtxCand, const FsContext *>;
    static constexpr bool kHasRng = (kTotalArgs >= 2u + kOutSuffix) && keel::IsSame<CtxCand, RngContext *>;
    static constexpr bool kHasPluginCtx = (kTotalArgs >= 2u + kOutSuffix) && keel::IsSame<CtxCand, PluginContext *>;
    static constexpr keel::usize kCtxCount = (kHasFs || kHasRng || kHasPluginCtx) ? 1u : 0u;
    static constexpr CtxKind kCtxKind = kHasFs ? CtxKind::Fs : (kHasRng ? CtxKind::Rng : (kHasPluginCtx ? CtxKind::Plugin : CtxKind::None));

    static constexpr keel::usize kOptsIdx = (kTotalArgs >= 2u + kOutSuffix + kCtxCount) ? (kTotalArgs - 2u - kOutSuffix - kCtxCount) : 0u;
    using OptsCand = typename SafeTypeAt<kOptsIdx, Args...>::Type;
    static constexpr bool kHasOpts = (kTotalArgs >= 2u + kOutSuffix + kCtxCount) && keel::IsSame<OptsCand, keel::ArrayRef<Value>>;
    static constexpr keel::usize kOptsCount = kHasOpts ? 1u : 0u;
    static constexpr keel::usize kFixedArity = kTotalArgs - 1u - kOutSuffix - kCtxCount - kOptsCount;

    static_assert(CheckValueRange<0u, kFixedArity, Args...>::kValue,
                  "Positional Value parameters must be const Value &");
};

template <auto Fn, typename Traits, typename... Prefix>
decltype(auto) callTail(keel::ArrayRef<Value> opts, const FsContext *fs, RngContext *rng,
                        PluginContext *pctx, keel::Allocator *mr, Prefix &&... prefix)
{
    if constexpr (Traits::kHasOpts) {
        if constexpr (Traits::kCtxKind == CtxKind::Fs) return Fn(keel::forward<Prefix>(prefix)..., opts, fs, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Rng) return Fn(keel::forward<Prefix>(prefix)..., opts, rng, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Plugin) return Fn(keel::forward<Prefix>(prefix)..., opts, pctx, mr);
        else return Fn(keel::forward<Prefix>(prefix)..., opts, mr);
    } else {
        if constexpr (Traits::kCtxKind == CtxKind::Fs) return Fn(keel::forward<Prefix>(prefix)..., fs, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Rng) return Fn(keel::forward<Prefix>(prefix)..., rng, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Plugin) return Fn(keel::forward<Prefix>(prefix)..., pctx, mr);
        else return Fn(keel::forward<Prefix>(prefix)..., mr);
    }
}

template <auto Fn, typename Traits, typename... Prefix>
void callMultiTail(keel::ArrayRef<Value> opts, const FsContext *fs, RngContext *rng,
                   PluginContext *pctx, keel::MutArrayRef<Value> outs, keel::Allocator *mr,
                   Prefix &&... prefix)
{
    if constexpr (Traits::kHasOpts) {
        if constexpr (Traits::kCtxKind == CtxKind::Fs) Fn(keel::forward<Prefix>(prefix)..., opts, fs, outs, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Rng) Fn(keel::forward<Prefix>(prefix)..., opts, rng, outs, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Plugin) Fn(keel::forward<Prefix>(prefix)..., opts, pctx, outs, mr);
        else Fn(keel::forward<Prefix>(prefix)..., opts, outs, mr);
    } else {
        if constexpr (Traits::kCtxKind == CtxKind::Fs) Fn(keel::forward<Prefix>(prefix)..., fs, outs, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Rng) Fn(keel::forward<Prefix>(prefix)..., rng, outs, mr);
        else if constexpr (Traits::kCtxKind == CtxKind::Plugin) Fn(keel::forward<Prefix>(prefix)..., pctx, outs, mr);
        else Fn(keel::forward<Prefix>(prefix)..., outs, mr);
    }
}

template <auto Fn, typename Traits, bool ZeroOutEmpty = false, keel::usize... Is>
void invokeBound(keel::ArrayRef<Value> args, keel::usize nargout,
                 keel::MutArrayRef<Value> outs, CallContext &ctx, IdxSeq<Is...>)
{
    keel::Allocator *mr = ctx.engine ? ctx.engine->allocator() : nullptr;
    const FsContext *fs = (Traits::kHasFs && ctx.engine) ? ctx.engine->fsContextPtr() : nullptr;
    RngContext *rng = (Traits::kHasRng && ctx.engine) ? &ctx.engine->rng() : nullptr;
    PluginContext *pctx = Traits::kHasPluginCtx ? ctx.engine : nullptr;
    const keel::ArrayRef<Value> opts =
        (Traits::kHasOpts && args.size() > Traits::kFixedArity) ? args.slice(Traits::kFixedArity) : keel::ArrayRef<Value>{};

    if constexpr (Traits::kHasMultiOut) {
        const keel::usize want = (nargout == 0u) ? (ZeroOutEmpty ? 0u : 1u) : nargout;
        keel::MutArrayRef<Value> outSlice(outs.data(), keel::min(want, outs.size()));
        callMultiTail<Fn, Traits>(opts, fs, rng, pctx, outSlice, mr, argOrUnset(args, Is)...);
    } else if constexpr (keel::IsSame<typename Traits::ReturnType, Value>) {
        Value result = callTail<Fn, Traits>(opts, fs, rng, pctx, mr, argOrUnset(args, Is)...);
        if (!outs.empty()) outs[0] = keel::move(result);
    } else {
        callTail<Fn, Traits>(opts, fs, rng, pctx, mr, argOrUnset(args, Is)...);
    }
}

template <typename IdxSeqT, CtxKind Ctx, bool HasOpts> struct MultiFnSig;
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::None,   false> { using Type = void (*)(ValueArgT<Is>..., keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::Fs,     false> { using Type = void (*)(ValueArgT<Is>..., const FsContext *, keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::Rng,    false> { using Type = void (*)(ValueArgT<Is>..., RngContext *, keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::Plugin, false> { using Type = void (*)(ValueArgT<Is>..., PluginContext *, keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::None,   true>  { using Type = void (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::Fs,     true>  { using Type = void (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, const FsContext *, keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::Rng,    true>  { using Type = void (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, RngContext *, keel::MutArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct MultiFnSig<IdxSeq<Is...>, CtxKind::Plugin, true>  { using Type = void (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, PluginContext *, keel::MutArrayRef<Value>, keel::Allocator *); };

template <keel::usize MaxArgs, CtxKind Ctx = CtxKind::None, bool HasOpts = false>
using MultiFnPtr = typename MultiFnSig<MakeIdxSeq<MaxArgs>, Ctx, HasOpts>::Type;

template <typename IdxSeqT, CtxKind Ctx, bool HasOpts> struct SingleFnSig;
template <keel::usize... Is> struct SingleFnSig<IdxSeq<Is...>, CtxKind::None,   false> { using Type = Value (*)(ValueArgT<Is>..., keel::Allocator *); };
template <keel::usize... Is> struct SingleFnSig<IdxSeq<Is...>, CtxKind::Rng,    false> { using Type = Value (*)(ValueArgT<Is>..., RngContext *, keel::Allocator *); };
template <keel::usize... Is> struct SingleFnSig<IdxSeq<Is...>, CtxKind::Plugin, false> { using Type = Value (*)(ValueArgT<Is>..., PluginContext *, keel::Allocator *); };
template <keel::usize... Is> struct SingleFnSig<IdxSeq<Is...>, CtxKind::None,   true>  { using Type = Value (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, keel::Allocator *); };
template <keel::usize... Is> struct SingleFnSig<IdxSeq<Is...>, CtxKind::Rng,    true>  { using Type = Value (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, RngContext *, keel::Allocator *); };
template <keel::usize... Is> struct SingleFnSig<IdxSeq<Is...>, CtxKind::Plugin, true>  { using Type = Value (*)(ValueArgT<Is>..., keel::ArrayRef<Value>, PluginContext *, keel::Allocator *); };

template <keel::usize MaxArgs, CtxKind Ctx = CtxKind::None, bool HasOpts = false>
using SingleFnPtr = typename SingleFnSig<MakeIdxSeq<MaxArgs>, Ctx, HasOpts>::Type;

using UnaryHintFnPtr = Value (*)(const Value &, Value *, keel::Allocator *);

// Structural NTTP wrapper preventing implicit function-pointer-to-bool conversion
// (MSVC C4305) during SFINAE overload resolution on multi-output entry helpers.
struct BoolFlag {
    bool value = false;
    consteval BoolFlag() noexcept = default;
    consteval BoolFlag(bool b) noexcept : value(b) {}
    template <typename T>
        requires (!keel::IsSame<T, bool>)
    BoolFlag(T) = delete;
};

} // namespace detail

// ── Stateless BuiltinFn wrappers (Name-first template parameter order) ──────

template <FixedName Name, auto Fn, keel::usize MinArgs = detail::kAutoArity, keel::usize MaxOuts = detail::kAutoArity, detail::BoolFlag ZeroOutEmpty = false>
void bind(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    using Traits = detail::FnTraits<decltype(Fn)>;
    constexpr keel::usize kMin = (MinArgs == detail::kAutoArity) ? Traits::kFixedArity : MinArgs;
    constexpr keel::usize kMaxOuts = (MaxOuts != detail::kAutoArity)
        ? MaxOuts : ((keel::IsSame<typename Traits::ReturnType, void> && !Traits::kHasMultiOut) ? 0u : 1u);

    if constexpr (Traits::kHasOpts) argcheck::checkNargin(args.size(), kMin, Name.ref());
    else argcheck::checkNargin(args.size(), kMin, Traits::kFixedArity, Name.ref());
    argcheck::checkNargout(nargout, kMaxOuts, Name.ref());

    detail::invokeBound<Fn, Traits, ZeroOutEmpty.value>(args, nargout, outs, ctx, detail::MakeIdxSeq<Traits::kFixedArity>{});
}

template <FixedName Name, detail::UnaryHintFnPtr Fn>
void bindHint(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 1u, 1u, Name.ref());
    argcheck::checkNargout(nargout, 1u, Name.ref());
    keel::Allocator *mr = ctx.engine ? ctx.engine->allocator() : nullptr;
    if (!outs.empty()) outs[0] = Fn(args[0], &outs[0], mr);
    else keel::discard(Fn(args[0], nullptr, mr));
}

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, detail::SingleFnPtr<MaxArgs, CtxKind::None, false> Fn>
void bindN(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, detail::SingleFnPtr<MaxArgs, CtxKind::Rng, false> Fn>
void bindNRng(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, detail::SingleFnPtr<MaxArgs, CtxKind::Plugin, false> Fn>
void bindNCtx(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::None, true> Fn>
void bindOpts(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::Rng, true> Fn>
void bindOptsRng(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::Plugin, true> Fn>
void bindOptsCtx(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::None, false> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMulti(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::Fs, false> Fn>
void bindMultiFs(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::Rng, false> Fn>
void bindMultiRng(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::Plugin, false> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiCtx(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::None, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiOpts(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, FixedArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::None, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiOpts(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Fs, true> Fn>
void bindMultiOptsFs(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, FixedArgs, MaxOuts>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Fs, true> Fn>
void bindMultiOptsFs(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Rng, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiOptsRng(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, FixedArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Rng, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiOptsRng(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Plugin, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiOptsCtx(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, FixedArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Plugin, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
void bindMultiOptsCtx(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx) { bind<Name, Fn, MinArgs, MaxOuts, ZeroOutEmpty>(args, nargout, outs, ctx); }

// ── Single-name constexpr BuiltinEntry table builders ───────────────────────

template <FixedName Name, auto Fn, keel::usize MinArgs = detail::kAutoArity, keel::usize MaxOuts = detail::kAutoArity>
[[nodiscard]] consteval BuiltinEntry entry() noexcept {
    using Traits = detail::FnTraits<decltype(Fn)>;
    constexpr keel::i32 kMaxOuts = (MaxOuts != detail::kAutoArity)
        ? keel::as<keel::i32>(MaxOuts)
        : ((keel::IsSame<typename Traits::ReturnType, void> && !Traits::kHasMultiOut) ? 0 : 1);
    return {detail::kNameStorage<Name>.ref(), &bind<Name, Fn, MinArgs, MaxOuts>, kMaxOuts};
}

template <FixedName Name, detail::UnaryHintFnPtr Fn>
[[nodiscard]] consteval BuiltinEntry entryHint() noexcept { return {detail::kNameStorage<Name>.ref(), &bindHint<Name, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, detail::SingleFnPtr<MaxArgs, CtxKind::None, false> Fn>
[[nodiscard]] consteval BuiltinEntry entryN() noexcept { return {detail::kNameStorage<Name>.ref(), &bindN<Name, MinArgs, MaxArgs, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, detail::SingleFnPtr<MaxArgs, CtxKind::Rng, false> Fn>
[[nodiscard]] consteval BuiltinEntry entryNRng() noexcept { return {detail::kNameStorage<Name>.ref(), &bindNRng<Name, MinArgs, MaxArgs, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, detail::SingleFnPtr<MaxArgs, CtxKind::Plugin, false> Fn>
[[nodiscard]] consteval BuiltinEntry entryNCtx() noexcept { return {detail::kNameStorage<Name>.ref(), &bindNCtx<Name, MinArgs, MaxArgs, Fn>, 1}; }

template <FixedName Name, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::None, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryOpts() noexcept { return {detail::kNameStorage<Name>.ref(), &bindOpts<Name, FixedArgs, FixedArgs, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::None, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryOpts() noexcept { return {detail::kNameStorage<Name>.ref(), &bindOpts<Name, MinArgs, FixedArgs, Fn>, 1}; }

template <FixedName Name, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::Rng, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryOptsRng() noexcept { return {detail::kNameStorage<Name>.ref(), &bindOptsRng<Name, FixedArgs, FixedArgs, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::Rng, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryOptsRng() noexcept { return {detail::kNameStorage<Name>.ref(), &bindOptsRng<Name, MinArgs, FixedArgs, Fn>, 1}; }

template <FixedName Name, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::Plugin, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryOptsCtx() noexcept { return {detail::kNameStorage<Name>.ref(), &bindOptsCtx<Name, FixedArgs, FixedArgs, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, detail::SingleFnPtr<FixedArgs, CtxKind::Plugin, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryOptsCtx() noexcept { return {detail::kNameStorage<Name>.ref(), &bindOptsCtx<Name, MinArgs, FixedArgs, Fn>, 1}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::None, false> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMulti() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMulti<Name, MinArgs, MaxArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::Fs, false> Fn>
[[nodiscard]] consteval BuiltinEntry entryMultiFs() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiFs<Name, MinArgs, MaxArgs, MaxOuts, Fn>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::Rng, false> Fn>
[[nodiscard]] consteval BuiltinEntry entryMultiRng() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiRng<Name, MinArgs, MaxArgs, MaxOuts, Fn>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize MaxArgs, keel::usize MaxOuts, detail::MultiFnPtr<MaxArgs, CtxKind::Plugin, false> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiCtx() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiCtx<Name, MinArgs, MaxArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::None, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiOpts() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOpts<Name, FixedArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::None, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiOpts() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOpts<Name, MinArgs, FixedArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Fs, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryMultiOptsFs() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOptsFs<Name, FixedArgs, MaxOuts, Fn>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Fs, true> Fn>
[[nodiscard]] consteval BuiltinEntry entryMultiOptsFs() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOptsFs<Name, MinArgs, FixedArgs, MaxOuts, Fn>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Rng, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiOptsRng() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOptsRng<Name, FixedArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Rng, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiOptsRng() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOptsRng<Name, MinArgs, FixedArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Plugin, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiOptsCtx() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOptsCtx<Name, FixedArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

template <FixedName Name, keel::usize MinArgs, keel::usize FixedArgs, keel::usize MaxOuts, detail::MultiFnPtr<FixedArgs, CtxKind::Plugin, true> Fn, detail::BoolFlag ZeroOutEmpty = false>
[[nodiscard]] consteval BuiltinEntry entryMultiOptsCtx() noexcept { return {detail::kNameStorage<Name>.ref(), &bindMultiOptsCtx<Name, MinArgs, FixedArgs, MaxOuts, Fn, ZeroOutEmpty>, keel::as<keel::i32>(MaxOuts)}; }

} // namespace numkit::sys
