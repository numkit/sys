// tests/datafun_datatypes_rng_test.cpp
#include <gtest/gtest.h>

#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <numkit/sys/datafun.hpp>
#include <numkit/sys/datatypes.hpp>
#include <numkit/sys/lite_context.hpp>
#include <numkit/sys/rng.hpp>

namespace {

using numkit::Value;
using numkit::ValueType;

TEST(SysDatafunTest, ReductionsScansDiffLogicalAndGrids)
{
    auto *mr = keel::default_allocator();
    Value m = Value::matrix(2u, 3u, ValueType::DOUBLE, mr);
    m.doubleDataMut()[0] = 1.0;
    m.doubleDataMut()[1] = 4.0;
    m.doubleDataMut()[2] = 2.0;
    m.doubleDataMut()[3] = 5.0;
    m.doubleDataMut()[4] = 3.0;
    m.doubleDataMut()[5] = 6.0;

    Value s = numkit::sys::sum(m, 1, mr);
    EXPECT_DOUBLE_EQ(s.doubleData()[0], 5.0);
    EXPECT_DOUBLE_EQ(s.doubleData()[1], 7.0);
    EXPECT_DOUBLE_EQ(s.doubleData()[2], 9.0);

    Value mn = numkit::sys::mean(m, 2, mr);
    EXPECT_DOUBLE_EQ(mn.doubleData()[0], 2.0);
    EXPECT_DOUBLE_EQ(mn.doubleData()[1], 5.0);

    auto [lo, hi] = numkit::sys::bounds(m, 1, mr);
    EXPECT_DOUBLE_EQ(lo.doubleData()[0], 1.0);
    EXPECT_DOUBLE_EQ(hi.doubleData()[2], 6.0);

    Value cs = numkit::sys::cumsum(m, 1, mr);
    EXPECT_DOUBLE_EQ(cs(1u, 2u), 9.0);

    Value df = numkit::sys::diff(m, 1, 2, mr);
    EXPECT_EQ(df.dims().rows(), 2u);
    EXPECT_EQ(df.dims().cols(), 2u);
    EXPECT_DOUBLE_EQ(df(0u, 0u), 1.0);

    Value a = numkit::sys::allOf(m, 1, mr);
    EXPECT_EQ(a.type(), ValueType::LOGICAL);
    EXPECT_EQ(a.logicalData()[0], 1u);

    Value ls = numkit::sys::linspace(0.0, 10.0, 5u, mr);
    EXPECT_EQ(ls.numel(), 5u);
    EXPECT_DOUBLE_EQ(ls(2u), 5.0);

    auto [mgX, mgY] = numkit::sys::meshgrid(ls, Value::matrix(1u, 2u, ValueType::DOUBLE, mr), mr);
    EXPECT_EQ(mgX.dims().rows(), 2u);
    EXPECT_EQ(mgY.dims().cols(), 5u);
}

TEST(SysDatatypesTest, CastsPredicatesLimitsAndEquality)
{
    auto *mr = keel::default_allocator();
    Value d = Value::scalar(300.0, mr);
    Value u8 = numkit::sys::uint8(d, mr);
    EXPECT_EQ(u8.type(), ValueType::UINT8);
    EXPECT_EQ(u8.uint8Data()[0], 255u);

    Value c = numkit::sys::cast(Value::scalar(5.0, mr), "int32", mr);
    EXPECT_EQ(c.type(), ValueType::INT32);
    EXPECT_EQ(c.int32Data()[0], 5);

    Value u32v = Value::matrix(1u, 1u, ValueType::UINT32, mr);
    u32v.uint32DataMut()[0] = 0x04030201u;
    Value tc = numkit::sys::typecast(u32v, "uint8", mr);
    EXPECT_EQ(tc.numel(), 4u);

    Value u16v = Value::matrix(1u, 1u, ValueType::UINT16, mr);
    u16v.uint16DataMut()[0] = 0x1234u;
    Value sb = numkit::sys::swapbytes(u16v, mr);
    EXPECT_EQ(sb.uint16Data()[0], 0x3412u);

    EXPECT_TRUE(numkit::sys::isnumeric(d, mr).toBool());
    EXPECT_TRUE(numkit::sys::allfinite(d, mr).toBool());
    EXPECT_DOUBLE_EQ(numkit::sys::epsEntry(Value(), mr).toScalar(), keel::Limits<keel::f64>::kEpsilon);

    Value nanVal = Value::scalar(keel::Limits<keel::f64>::quiet_nan(), mr);
    EXPECT_FALSE(numkit::sys::isequal(nanVal, nanVal, mr).toBool());
    EXPECT_TRUE(numkit::sys::isequaln(nanVal, nanVal, mr).toBool());
}

TEST(SysRngOpsAndHooksTest, RngOptionsRandStreamAndLiteHooks)
{
    auto *mr = keel::default_allocator();
    numkit::sys::RngContext rngCtx;
    numkit::sys::LitePluginContext ctx(&rngCtx, mr);
    EXPECT_NE(ctx.fsContextMutPtr(), nullptr);
    ctx.outputText("hello");
    ctx.syncEnv(nullptr);
    ctx.registerBuiltinClassSource("classdef Dummy\nend\n");
    numkit::sys::HelpItem items[1] = {{"f", "f(x)", "summary"}};
    ctx.registerHelpTopic("cat", "Title", false, items);

    numkit::sys::registerRandStreamClass(ctx);
    const numkit::BuiltinClass *cls = ctx.findClass("RandStream");
    ASSERT_NE(cls, nullptr);
    ASSERT_TRUE(cls->construct);

    numkit::CallContext cc{&ctx, nullptr};
    Value ctorArgs[3] = {
        Value::fromString("mt19937ar", mr),
        Value::fromString("Seed", mr),
        Value::scalar(123.0, mr)
    };
    Value streamObj = cls->construct(ctorArgs, cc);
    EXPECT_TRUE(streamObj.isObject());

    Value rArgs[3] = {streamObj, Value::scalar(2.0, mr), Value::scalar(2.0, mr)};
    Value r1 = numkit::sys::rand(rArgs, &ctx.rng(), mr);
    EXPECT_EQ(r1.dims().rows(), 2u);
    EXPECT_EQ(r1.dims().cols(), 2u);

    Value rs = numkit::sys::rands({}, &ctx.rng(), mr);
    EXPECT_GE(rs.toScalar(), -1.0);
    EXPECT_LE(rs.toScalar(), 1.0);

    Value rngOut[1];
    Value rngSeedArg[1] = {Value::scalar(7.0, mr)};
    numkit::sys::rng(rngSeedArg, &ctx.rng(), rngOut, mr);
    EXPECT_TRUE(rngOut[0].isStruct());

    Value riArg[2] = {Value::scalar(10.0, mr), Value::fromString("int32", mr)};
    Value ri = numkit::sys::randi(riArg, &ctx.rng(), mr);
    EXPECT_EQ(ri.type(), ValueType::INT32);
}

} // namespace
