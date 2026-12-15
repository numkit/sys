#include <gtest/gtest.h>

#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>

#include <numkit/sys/rng_context.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/subscripts.hpp>

namespace {

using numkit::Value;

TEST(SysRngContextTest, SeededStreamsAndStateRestore)
{
    auto *mr = keel::default_allocator();
    numkit::sys::RngContext rng;
    rng.seed(42u);

    keel::f64 u1[4]{};
    rng.fillUniform(keel::MutArrayRef<keel::f64>(u1, 4u));
    for (keel::usize i = 0u; i < 4u; ++i) {
        EXPECT_GT(u1[i], 0.0);
        EXPECT_LT(u1[i], 1.0);
    }

    Value st = rng.state(mr);
    keel::f64 n1[4]{};
    rng.fillNormal(keel::MutArrayRef<keel::f64>(n1, 4u), 2.0);

    rng.restore(st);
    keel::f64 n2[4]{};
    rng.fillNormal(keel::MutArrayRef<keel::f64>(n2, 4u), 2.0);
    for (keel::usize i = 0u; i < 4u; ++i)
        EXPECT_DOUBLE_EQ(n1[i], n2[i]);

    keel::c64 ray[3]{};
    rng.fillRayleighCN01(keel::MutArrayRef<keel::c64>(ray, 3u));
    EXPECT_TRUE(keel::is_finite(ray[0].real()) && keel::is_finite(ray[0].imag()));
}

TEST(SysRngContextTest, ParseRngDimsAndSampleRngSameNumel)
{
    auto *mr = keel::default_allocator();
    numkit::sys::RngContext rng;
    rng.seed(7u);

    const Value szArgs[2] = {Value::scalar(2.0, mr), Value::scalar(3.0, mr)};
    auto dims = numkit::sys::parseRngDims(keel::ArrayRef<Value>(szArgs, 2u), "testrng", mr);
    ASSERT_EQ(dims.size(), 2u);
    EXPECT_EQ(dims[0], 2u);
    EXPECT_EQ(dims[1], 3u);

    const Value mu = Value::scalar(10.0, mr);
    const Value sigma = Value::scalar(2.0, mr);
    Value samples = numkit::sys::sampleRngSameNumel(
        rng,
        [](numkit::sys::RngContext &r, keel::f64 m, keel::f64 s) { return m + s * r.nextNormal(); },
        keel::ArrayRef<Value>(szArgs, 2u),
        mr,
        "testrng",
        mu,
        sigma);
    EXPECT_EQ(samples.dims().rows(), 2u);
    EXPECT_EQ(samples.dims().cols(), 3u);
    for (keel::usize i = 0u; i < 6u; ++i)
        EXPECT_TRUE(keel::is_finite(numkit::doubleElem(samples, i)));
}

} // namespace
