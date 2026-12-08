#include <gtest/gtest.h>

#include <keel/core.h>
#include <keel/memory.h>
#include <numkit/sys/broadcast.hpp>
#include <numkit/sys/coercions.hpp>
#include <numkit/sys/deflate.hpp>
#include <numkit/sys/reductions.hpp>
#include <numkit/sys/rng.hpp>
#include <numkit/sys/tensor_dispatch.hpp>
#include <numkit/sys/transform.hpp>

namespace {

using numkit::Value;
using numkit::ValueType;

TEST(SysRngAndDispatchTest, SeededRngAndStateRestore)
{
    auto *mr = keel::default_allocator();
    numkit::sys::RngContext rng;
    rng.seed(42u);
    Value a = numkit::sys::rand(rng, 2u, 3u, 0u, mr);
    Value st = rng.state(mr);
    Value b1 = numkit::sys::randn(rng, 2u, 2u, 0u, mr);
    rng.restore(st);
    Value b2 = numkit::sys::randn(rng, 2u, 2u, 0u, mr);
    EXPECT_EQ(a.dims().rows(), 2u);
    EXPECT_EQ(a.dims().cols(), 3u);
    for (keel::usize i = 0u; i < 4u; ++i)
        EXPECT_DOUBLE_EQ(b1(i), b2(i));

    Value rp = numkit::sys::randperm(rng, 5u, 3u, mr);
    EXPECT_EQ(rp.dims().rows(), 1u);
    EXPECT_EQ(rp.dims().cols(), 3u);
}

TEST(SysRngAndDispatchTest, CoercionsReductionsAndElementwise)
{
    auto *mr = keel::default_allocator();
    Value x = Value::matrixUninit(2u, 2u, ValueType::SINGLE, mr);
    x.singleDataMut()[0] = 1.0f;
    x.singleDataMut()[1] = 2.0f;
    x.singleDataMut()[2] = 3.0f;
    x.singleDataMut()[3] = 4.0f;

    Value xd = numkit::sys::widenSingleToDouble(x, mr);
    EXPECT_EQ(xd.type(), ValueType::DOUBLE);
    EXPECT_DOUBLE_EQ(xd(1u, 1u), 4.0);

    Value sq = numkit::sys::unaryDouble(xd, [](keel::f64 v) { return v * v; }, mr);
    EXPECT_DOUBLE_EQ(sq(1u, 1u), 16.0);

    Value r = numkit::sys::applyAlongDim(xd, 1, [](keel::usize, keel::f64 *slice, keel::usize n) {
        keel::f64 s = 0.0;
        for (keel::usize i = 0u; i < n; ++i) s += slice[i];
        return s;
    }, mr);
    EXPECT_EQ(r.dims().rows(), 1u);
    EXPECT_EQ(r.dims().cols(), 2u);
    EXPECT_DOUBLE_EQ(r(0u), 3.0);
    EXPECT_DOUBLE_EQ(r(1u), 7.0);

    const keel::u8 raw[4] = {1u, 2u, 3u, 4u};
    auto comp = numkit::sys::zlibCompress(raw, 4u, 6, mr);
    auto decomp = numkit::sys::zlibDecompress(comp.data(), comp.size(), 4u, 1024u, mr);
    EXPECT_EQ(decomp.size(), 4u);
    EXPECT_EQ(decomp[3], 4u);
}

} // namespace
