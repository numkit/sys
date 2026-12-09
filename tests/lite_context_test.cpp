// tests/lite_context_test.cpp
#include <numkit/sys/bind.hpp>
#include <numkit/sys/crypto.hpp>
#include <numkit/sys/lite_context.hpp>
#include <numkit/sys/rng_context.hpp>
#include <gtest/gtest.h>

namespace {

numkit::Value addOpt(const numkit::Value &a, const numkit::Value &b = numkit::Value(),
                     keel::Allocator *mr = nullptr)
{
    const keel::f64 x = a.toScalar();
    const keel::f64 y = b.isUnset() ? 10.0 : b.toScalar();
    return numkit::Value::scalar(x + y, mr);
}

void sumAndDiff(const numkit::Value &a,
                const numkit::Value &b,
                keel::MutArrayRef<numkit::Value> outs,
                keel::Allocator *mr)
{
    const keel::f64 x = a.toScalar();
    const keel::f64 y = b.toScalar();
    if (outs.size() >= 1u) outs[0] = numkit::Value::scalar(x + y, mr);
    if (outs.size() >= 2u) outs[1] = numkit::Value::scalar(x - y, mr);
}

numkit::Value sumOpts(const numkit::Value &base, keel::ArrayRef<numkit::Value> opts,
                      keel::Allocator *mr)
{
    keel::f64 acc = base.toScalar();
    for (const auto &v : opts) acc += v.toScalar();
    return numkit::Value::scalar(acc, mr);
}

void multiFs(const numkit::Value &tag,
             const numkit::FsContext *fs,
             keel::MutArrayRef<numkit::Value> outs,
             keel::Allocator *mr)
{
    const auto &activeFs = fs ? *fs : numkit::FsContext::defaultNative();
    auto rp = activeFs.resolvePath(tag.toString().as_ref());
    outs[0] = numkit::Value::fromString(rp.path.as_ref(), mr);
    if (outs.size() >= 2u) outs[1] = numkit::Value::scalar(rp.fs ? 1.0 : 0.0, mr);
}

void multiOpts(const numkit::Value &a,
               keel::ArrayRef<numkit::Value> opts,
               keel::MutArrayRef<numkit::Value> outs,
               keel::Allocator *mr)
{
    keel::f64 acc = a.toScalar();
    for (const auto &v : opts) acc += v.toScalar();
    outs[0] = numkit::Value::scalar(acc, mr);
    if (outs.size() >= 2u) outs[1] = numkit::Value::scalar(keel::as<keel::f64>(opts.size()), mr);
}

void sum8(const numkit::Value &v0, const numkit::Value &v1, const numkit::Value &v2,
          const numkit::Value &v3, const numkit::Value &v4, const numkit::Value &v5,
          const numkit::Value &v6, const numkit::Value &v7,
          keel::MutArrayRef<numkit::Value> outs, keel::Allocator *mr)
{
    const keel::f64 s = v0.toScalar() + (v1.isUnset() ? 0.0 : v1.toScalar())
                      + (v2.isUnset() ? 0.0 : v2.toScalar())
                      + (v3.isUnset() ? 0.0 : v3.toScalar())
                      + (v4.isUnset() ? 0.0 : v4.toScalar())
                      + (v5.isUnset() ? 0.0 : v5.toScalar())
                      + (v6.isUnset() ? 0.0 : v6.toScalar())
                      + (v7.isUnset() ? 0.0 : v7.toScalar());
    outs[0] = numkit::Value::scalar(s, mr);
    if (outs.size() >= 2u) outs[1] = numkit::Value::scalar(8.0, mr);
}

void sum8(const numkit::Value &v0, const numkit::Value &v1, const numkit::Value &v2,
          const numkit::Value &v3, const numkit::Value &v4, const numkit::Value &v5,
          const numkit::Value &v6,
          keel::MutArrayRef<numkit::Value> outs, keel::Allocator *mr)
{
    outs[0] = numkit::Value::scalar(0.0, mr);
    (void)v0; (void)v1; (void)v2; (void)v3; (void)v4; (void)v5; (void)v6;
}

numkit::Value withPluginCtx(const numkit::Value &x, numkit::PluginContext *pctx,
                            keel::Allocator *mr)
{
    const keel::f64 flag = (pctx && pctx->allocator() != nullptr) ? 100.0 : 0.0;
    return numkit::Value::scalar(x.toScalar() + flag, mr);
}

numkit::Value overloadedHint(const numkit::Value &x, numkit::Value *hint, keel::Allocator *mr)
{
    return numkit::Value::scalar(x.toScalar() + (hint ? 10.0 : 0.0), mr);
}

numkit::Value overloadedHint(const numkit::Value &x, keel::Allocator *mr)
{
    return overloadedHint(x, nullptr, mr);
}

numkit::Value zeroFixedOpts(keel::ArrayRef<numkit::Value> opts, keel::Allocator *mr)
{
    return numkit::Value::scalar(keel::as<keel::f64>(opts.size()) + 42.0, mr);
}

numkit::Value overloadedRngOpts(keel::ArrayRef<numkit::Value> opts,
                                numkit::RngContext *rng,
                                keel::Allocator *mr)
{
    const keel::f64 bump = rng ? 1.0 : 0.0;
    return numkit::Value::scalar(keel::as<keel::f64>(opts.size()) + bump, mr);
}

void rngMultiZeroOut(keel::ArrayRef<numkit::Value> opts,
                     numkit::RngContext *,
                     keel::MutArrayRef<numkit::Value> outs,
                     keel::Allocator *mr)
{
    if (!outs.empty())
        outs[0] = numkit::Value::scalar(keel::as<keel::f64>(opts.size()) + 99.0, mr);
}

} // namespace

TEST(LitePluginContextTest, RegisterResolveAndInvoke)
{
    numkit::sys::RngContext rngCtx;
    numkit::sys::LitePluginContext ctx(&rngCtx);
    EXPECT_NE(ctx.allocator(), nullptr);

    ctx.registerFunction("demo", "add_two", [](keel::ArrayRef<numkit::Value> args,
                                               keel::usize /*nargout*/,
                                               keel::MutArrayRef<numkit::Value> outs,
                                               numkit::CallContext &c) {
        keel::f64 a = args.size() > 0 ? args[0].toScalar() : 0.0;
        keel::f64 b = args.size() > 1 ? args[1].toScalar() : 0.0;
        if (!outs.empty()) outs[0] = numkit::Value::scalar(a + b, c.engine->allocator());
    });

    EXPECT_TRUE(ctx.hasFunction("demo", "add_two"));
    const numkit::ExternalFunc *fn = ctx.resolve("demo", "add_two");
    ASSERT_NE(fn, nullptr);

    numkit::Value in[2] = {numkit::Value::scalar(12.5), numkit::Value::scalar(7.5)};
    numkit::Value out;
    ctx.invokeResolved(fn, keel::ArrayRef<numkit::Value>(in, 2), 1, keel::MutArrayRef<numkit::Value>(&out, 1));
    EXPECT_DOUBLE_EQ(out.toScalar(), 20.0);
}

TEST(LitePluginContextTest, SysBindVariantsAndDefaultNativeFs)
{
    const auto &defFs = numkit::FsContext::defaultNative();
    auto rp = defFs.resolvePath("sample.wav");
    EXPECT_NE(rp.fs, nullptr);

    numkit::sys::RngContext rngCtx;
    numkit::sys::LitePluginContext ctx(&rngCtx);
    constexpr numkit::BuiltinEntry entries[] = {
        numkit::sys::entry<"addOpt", &addOpt, 1u>(),
        numkit::sys::entryMulti<"sumAndDiff", 2u, 2u, 2u, &sumAndDiff>(),
        numkit::sys::entry<"sumOpts", &sumOpts, 1u>(),
        numkit::sys::entryMultiFs<"multiFs", 1u, 1u, 2u, &multiFs>(),
        numkit::sys::entryMultiOpts<"multiOpts", 1u, 2u, &multiOpts>(),
        numkit::sys::entryMulti<"sum8", 1u, 8u, 2u, &sum8>(),
        numkit::sys::entry<"withPluginCtx", &withPluginCtx, 1u>(),
    };
    ctx.registerFunctions("demo", keel::ArrayRef<numkit::BuiltinEntry>(entries));

    numkit::Value out[2];
    numkit::Value args1[1] = {numkit::Value::scalar(5.0)};
    ctx.invokeResolved(ctx.resolve("demo", "addOpt"), keel::ArrayRef<numkit::Value>(args1, 1),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 15.0);

    numkit::Value args2[2] = {numkit::Value::scalar(9.0), numkit::Value::scalar(4.0)};
    ctx.invokeResolved(ctx.resolve("demo", "sumAndDiff"), keel::ArrayRef<numkit::Value>(args2, 2),
                       2, keel::MutArrayRef<numkit::Value>(out, 2));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 13.0);
    EXPECT_DOUBLE_EQ(out[1].toScalar(), 5.0);

    numkit::Value args3[3] = {numkit::Value::scalar(1.0), numkit::Value::scalar(2.0), numkit::Value::scalar(3.0)};
    ctx.invokeResolved(ctx.resolve("demo", "sumOpts"), keel::ArrayRef<numkit::Value>(args3, 3),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 6.0);

    numkit::Value fsArg[1] = {numkit::Value::fromString("clip.wav")};
    ctx.invokeResolved(ctx.resolve("demo", "multiFs"), keel::ArrayRef<numkit::Value>(fsArg, 1),
                       2, keel::MutArrayRef<numkit::Value>(out, 2));
    EXPECT_DOUBLE_EQ(out[1].toScalar(), 1.0);

    ctx.invokeResolved(ctx.resolve("demo", "multiOpts"), keel::ArrayRef<numkit::Value>(args3, 3),
                       2, keel::MutArrayRef<numkit::Value>(out, 2));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 6.0);
    EXPECT_DOUBLE_EQ(out[1].toScalar(), 2.0);

    numkit::Value args8[8];
    for (keel::usize i = 0u; i < 8u; ++i) args8[i] = numkit::Value::scalar(keel::as<keel::f64>(i + 1u));
    ctx.invokeResolved(ctx.resolve("demo", "sum8"), keel::ArrayRef<numkit::Value>(args8, 8),
                       2, keel::MutArrayRef<numkit::Value>(out, 2));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 36.0);
    EXPECT_DOUBLE_EQ(out[1].toScalar(), 8.0);

    ctx.invokeResolved(ctx.resolve("demo", "withPluginCtx"), keel::ArrayRef<numkit::Value>(args1, 1),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 105.0);

    constexpr numkit::BuiltinEntry wave2Entries[] = {
        numkit::sys::entryHint<"overloadedHint", &overloadedHint>(),
        numkit::sys::entryN<"addOptN", 1u, 2u, &addOpt>(),
        numkit::sys::entryOpts<"zeroFixedOpts", 0u, &zeroFixedOpts>(),
        numkit::sys::entryOptsRng<"overloadedRngOpts", 0u, &overloadedRngOpts>(),
        numkit::sys::entryMultiOptsRng<"rngMultiZeroOut", 0u, 0u, 1u, &rngMultiZeroOut, true>(),
    };
    ctx.registerFunctions("wave2", keel::ArrayRef<numkit::BuiltinEntry>(wave2Entries));

    ctx.invokeResolved(ctx.resolve("wave2", "overloadedHint"), keel::ArrayRef<numkit::Value>(args1, 1),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 15.0);

    ctx.invokeResolved(ctx.resolve("wave2", "addOptN"), keel::ArrayRef<numkit::Value>(args1, 1),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 15.0);

    ctx.invokeResolved(ctx.resolve("wave2", "zeroFixedOpts"), keel::ArrayRef<numkit::Value>{},
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 42.0);

    ctx.invokeResolved(ctx.resolve("wave2", "overloadedRngOpts"), keel::ArrayRef<numkit::Value>(args2, 2),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 3.0);

    out[0] = numkit::Value::scalar(777.0);
    ctx.invokeResolved(ctx.resolve("wave2", "rngMultiZeroOut"), keel::ArrayRef<numkit::Value>(args2, 2),
                       0, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 777.0);

    ctx.invokeResolved(ctx.resolve("wave2", "rngMultiZeroOut"), keel::ArrayRef<numkit::Value>(args2, 2),
                       1, keel::MutArrayRef<numkit::Value>(out, 1));
    EXPECT_DOUBLE_EQ(out[0].toScalar(), 101.0);
}

TEST(LitePluginContextTest, RegisterCryptoBuiltins)
{
    numkit::sys::RngContext rngCtx;
    numkit::sys::LitePluginContext ctx(&rngCtx);
    numkit::sys::registerCryptoBuiltins(ctx);

    EXPECT_NE(ctx.findClass("java.security.MessageDigest"), nullptr);
    const auto *getInst = ctx.resolve("", "java.security.MessageDigest.getInstance");
    const auto *isEq = ctx.resolve("", "java.security.MessageDigest.isEqual");
    ASSERT_NE(getInst, nullptr);
    ASSERT_NE(isEq, nullptr);

    numkit::Value alg = numkit::Value::fromString("SHA-256");
    numkit::Value md;
    ctx.invokeResolved(getInst, keel::ArrayRef<numkit::Value>(&alg, 1u), 1u,
                       keel::MutArrayRef<numkit::Value>(&md, 1u));
    ASSERT_TRUE(md.isObject());

    const auto *cls = ctx.findClass("java.security.MessageDigest");
    ASSERT_NE(cls, nullptr);
    const auto *digestMethod = cls->methods.get("digest");
    ASSERT_NE(digestMethod, nullptr);

    numkit::Value msg = numkit::Value::fromString("abc");
    numkit::Value digestA;
    numkit::CallContext cctx{&ctx, nullptr};
    (*digestMethod)(md, keel::ArrayRef<numkit::Value>(&msg, 1u), 1u,
                    keel::MutArrayRef<numkit::Value>(&digestA, 1u), cctx);
    EXPECT_EQ(digestA.numel(), 32u);

    numkit::Value md2;
    ctx.invokeResolved(getInst, keel::ArrayRef<numkit::Value>(&alg, 1u), 1u,
                       keel::MutArrayRef<numkit::Value>(&md2, 1u));
    numkit::Value digestB;
    (*digestMethod)(md2, keel::ArrayRef<numkit::Value>(&msg, 1u), 1u,
                    keel::MutArrayRef<numkit::Value>(&digestB, 1u), cctx);

    numkit::Value eqArgs[2] = {digestA, digestB};
    numkit::Value eqOut;
    ctx.invokeResolved(isEq, keel::ArrayRef<numkit::Value>(eqArgs, 2u), 1u,
                       keel::MutArrayRef<numkit::Value>(&eqOut, 1u));
    EXPECT_TRUE(eqOut.toBool());
}
