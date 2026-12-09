// tests/ops_elfun_test.cpp
#include <gtest/gtest.h>

#include <keel/core.h>
#include <keel/math.h>
#include <keel/memory.h>
#include <numkit/sys/compare.hpp>
#include <numkit/sys/elfun.hpp>
#include <numkit/sys/ops.hpp>

namespace {

using numkit::Value;
using numkit::ValueType;

TEST(SysOpsTest, ElementwiseArithPowerCmpAndLogical)
{
    auto *mr = keel::default_allocator();
    Value a = Value::matrix(2u, 2u, ValueType::DOUBLE, mr);
    a.doubleDataMut()[0] = 2.0;
    a.doubleDataMut()[1] = 4.0;
    a.doubleDataMut()[2] = 6.0;
    a.doubleDataMut()[3] = 8.0;

    Value b = Value::scalar(2.0, mr);
    Value p = numkit::sys::plus(a, b, mr);
    EXPECT_DOUBLE_EQ(p(0u, 0u), 4.0);
    EXPECT_DOUBLE_EQ(p(1u, 1u), 10.0);

    Value m = numkit::sys::minus(a, b, mr);
    EXPECT_DOUBLE_EQ(m(0u, 0u), 0.0);

    Value t = numkit::sys::times(a, b, mr);
    EXPECT_DOUBLE_EQ(t(1u, 0u), 8.0);

    Value rd = numkit::sys::rdivide(a, b, mr);
    EXPECT_DOUBLE_EQ(rd(1u, 1u), 4.0);

    Value ld = numkit::sys::ldivide(b, a, mr);
    EXPECT_DOUBLE_EQ(ld(1u, 1u), 4.0);

    Value ep = numkit::sys::elementPower(a, b, mr);
    EXPECT_DOUBLE_EQ(ep(0u, 0u), 4.0);
    EXPECT_DOUBLE_EQ(ep(1u, 1u), 64.0);

    Value ep2 = numkit::sys::power(a, b, mr);
    EXPECT_DOUBLE_EQ(ep2(0u, 1u), 36.0);

    Value g = numkit::sys::gt(a, Value::scalar(5.0, mr), mr);
    EXPECT_EQ(g.type(), ValueType::LOGICAL);
    EXPECT_EQ(g.logicalData()[0], 0u);
    EXPECT_EQ(g.logicalData()[2], 1u);

    Value f = numkit::sys::ltFast(a, Value::scalar(5.0, mr), mr);
    EXPECT_EQ(f.logicalData()[0], 1u);
    EXPECT_EQ(f.logicalData()[3], 0u);

    Value x = numkit::sys::logical_xor(g, f, mr);
    EXPECT_EQ(x.logicalData()[0], 1u);
    EXPECT_EQ(x.logicalData()[2], 1u);
}

TEST(SysOpsTest, UnaryTransposeBitwiseAndIdivide)
{
    auto *mr = keel::default_allocator();
    Value c = Value::matrix(2u, 2u, ValueType::COMPLEX, mr);
    c.complexDataMut()[0] = {1.0, 2.0};
    c.complexDataMut()[1] = {3.0, -4.0};
    c.complexDataMut()[2] = {5.0, 6.0};
    c.complexDataMut()[3] = {7.0, 0.0};

    Value tc = numkit::sys::transposeNC(c, mr);
    EXPECT_DOUBLE_EQ(tc.complexData()[1].real(), 5.0);
    EXPECT_DOUBLE_EQ(tc.complexData()[1].imag(), 6.0);

    Value ct = numkit::sys::ctranspose(c, mr);
    EXPECT_DOUBLE_EQ(ct.complexData()[1].real(), 5.0);
    EXPECT_DOUBLE_EQ(ct.complexData()[1].imag(), -6.0);

    Value neg = numkit::sys::uminus(Value::scalar(5.0, mr), mr);
    EXPECT_DOUBLE_EQ(neg.toScalar(), -5.0);

    Value i1 = Value::matrix(1u, 1u, ValueType::INT32, mr);
    i1.int32DataMut()[0] = 7;
    Value i2 = Value::matrix(1u, 1u, ValueType::INT32, mr);
    i2.int32DataMut()[0] = 2;
    Value iq = numkit::sys::idivide(i1, i2, "ceil", mr);
    EXPECT_DOUBLE_EQ(iq.toScalar(), 4.0);

    Value ba = numkit::sys::bitand_(Value::scalar(12.0, mr), Value::scalar(10.0, mr), mr);
    EXPECT_DOUBLE_EQ(ba.toScalar(), 8.0);
    Value bs = numkit::sys::bitshift(Value::scalar(3.0, mr), Value::scalar(2.0, mr), mr);
    EXPECT_DOUBLE_EQ(bs.toScalar(), 12.0);
}

TEST(SysElfunTest, TrigHyperbolicCoordExpAndRounding)
{
    auto *mr = keel::default_allocator();
    Value zero = Value::scalar(0.0, mr);
    EXPECT_NEAR(numkit::sys::sin(zero, mr).toScalar(), 0.0, 1e-12);
    EXPECT_NEAR(numkit::sys::cos(zero, mr).toScalar(), 1.0, 1e-12);
    EXPECT_NEAR(numkit::sys::sind(Value::scalar(30.0, mr), mr).toScalar(), 0.5, 1e-12);
    EXPECT_NEAR(numkit::sys::cospi(Value::scalar(1.0, mr), mr).toScalar(), -1.0, 1e-12);
    EXPECT_NEAR(numkit::sys::sech(zero, mr).toScalar(), 1.0, 1e-12);
    EXPECT_NEAR(numkit::sys::deg2rad(Value::scalar(180.0, mr), mr).toScalar(), keel::kPi, 1e-12);

    auto pol = numkit::sys::cart2pol(Value::scalar(3.0, mr), Value::scalar(4.0, mr), mr);
    EXPECT_NEAR(pol.rho.toScalar(), 5.0, 1e-12);
    auto cart = numkit::sys::pol2cart(pol.theta, pol.rho, mr);
    EXPECT_NEAR(cart.x.toScalar(), 3.0, 1e-12);
    EXPECT_NEAR(cart.y.toScalar(), 4.0, 1e-12);

    EXPECT_NEAR(numkit::sys::exp(zero, mr).toScalar(), 1.0, 1e-12);
    EXPECT_NEAR(numkit::sys::hypot(Value::scalar(3.0, mr), Value::scalar(4.0, mr), mr).toScalar(), 5.0, 1e-12);
    EXPECT_NEAR(numkit::sys::nthroot(Value::scalar(-8.0, mr), Value::scalar(3.0, mr), mr).toScalar(), -2.0, 1e-12);
    EXPECT_DOUBLE_EQ(numkit::sys::roundN(Value::scalar(12.345, mr), 2, false, mr).toScalar(), 12.35);
    EXPECT_DOUBLE_EQ(numkit::sys::mod(Value::scalar(-1.0, mr), Value::scalar(3.0, mr), mr).toScalar(), 2.0);
    EXPECT_DOUBLE_EQ(numkit::sys::rem(Value::scalar(-1.0, mr), Value::scalar(3.0, mr), mr).toScalar(), -1.0);
}

TEST(SysElfunTest, ComplexCplxpairUnwrapAndHintReuse)
{
    auto *mr = keel::default_allocator();
    Value v = Value::matrix(1u, 4u, ValueType::COMPLEX, mr);
    v.complexDataMut()[0] = {1.0, -2.0};
    v.complexDataMut()[1] = {3.0, 0.0};
    v.complexDataMut()[2] = {1.0, 2.0};
    v.complexDataMut()[3] = {0.0, 0.0};

    Value cp = numkit::sys::cplxpair(v, mr);
    EXPECT_EQ(cp.type(), ValueType::COMPLEX);
    EXPECT_DOUBLE_EQ(cp.complexData()[0].real(), 1.0);
    EXPECT_DOUBLE_EQ(cp.complexData()[0].imag(), -2.0);
    EXPECT_DOUBLE_EQ(cp.complexData()[1].real(), 1.0);
    EXPECT_DOUBLE_EQ(cp.complexData()[1].imag(), 2.0);
    EXPECT_DOUBLE_EQ(cp.complexData()[2].real(), 0.0);
    EXPECT_DOUBLE_EQ(cp.complexData()[3].real(), 3.0);

    Value x = Value::matrix(1u, 3u, ValueType::DOUBLE, mr);
    x.doubleDataMut()[0] = 0.0;
    x.doubleDataMut()[1] = 1.0;
    x.doubleDataMut()[2] = 2.0;
    Value hint = Value::matrix(1u, 3u, ValueType::DOUBLE, mr);
    const keel::f64 *hintPtr = hint.doubleData();
    Value res = numkit::sys::sin(x, &hint, mr);
    EXPECT_EQ(res.doubleData(), hintPtr);
    EXPECT_NEAR(res.doubleData()[1], keel::sin(1.0), 1e-12);
}

} // namespace
