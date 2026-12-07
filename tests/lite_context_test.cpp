// tests/lite_context_test.cpp
#include <numkit/sys/bind.hpp>
#include <numkit/sys/lite_context.hpp>
#include <gtest/gtest.h>

namespace {

numkit::Value addOpt(const numkit::Value &a, const numkit::Value &b = numkit::Value(),
                     keel::Allocator *mr = nullptr)
{
    const keel::f64 x = a.toScalar();
    const keel::f64 y = b.isUnset() ? 10.0 : b.toScalar();
    return numkit::Value::scalar(x + y, mr);
}

void sumAndDiff(keel::MutArrayRef<numkit::Value> outs,
                const numkit::Value &a,
                const numkit::Value &b,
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

void multiFs(keel::MutArrayRef<numkit::Value> outs, const numkit::Value &tag,
             const numkit::FsContext *fs, keel::Allocator *mr)
{
    const auto &activeFs = fs ? *fs : numkit::FsContext::defaultNative();
    auto rp = activeFs.resolvePath(tag.toString().as_ref());
    outs[0] = numkit::Value::fromString(rp.path.as_ref(), mr);
    if (outs.size() >= 2u) outs[1] = numkit::Value::scalar(rp.fs ? 1.0 : 0.0, mr);
}

void multiOpts(keel::MutArrayRef<numkit::Value> outs, const numkit::Value &a,
               keel::ArrayRef<numkit::Value> opts, keel::Allocator *mr)
{
    keel::f64 acc = a.toScalar();
    for (const auto &v : opts) acc += v.toScalar();
    outs[0] = numkit::Value::scalar(acc, mr);
    if (outs.size() >= 2u) outs[1] = numkit::Value::scalar(keel::as<keel::f64>(opts.size()), mr);
}

} // namespace

TEST(LitePluginContextTest, RegisterResolveAndInvoke)
{
    numkit::sys::LitePluginContext ctx;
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

    numkit::sys::LitePluginContext ctx;
    constexpr numkit::BuiltinEntry entries[] = {
        {"addOpt", &numkit::sys::bind<&addOpt, "addOpt", 1u>},
        {"sumAndDiff", &numkit::sys::bindMulti<"sumAndDiff", 2u, 2u, 2u, &sumAndDiff>},
        {"sumOpts", &numkit::sys::bind<&sumOpts, "sumOpts", 1u>},
        {"multiFs", &numkit::sys::bindMultiFs<"multiFs", 1u, 1u, 2u, &multiFs>},
        {"multiOpts", &numkit::sys::bindMultiOpts<"multiOpts", 1u, 2u, &multiOpts>},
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
}
