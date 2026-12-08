// src/rng.cpp
// Value-producing random generators + RngContext rng() control delegating to keel::random.

#include <keel/arena.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/random.h>
#include <keel/ref.h>

#include <numkit/sys/rng.hpp>
#include <numkit/value/error.hpp>

namespace numkit::sys {

keel::f64 RngContext::v5Normal() noexcept
{
    return stream_.v5_normal();
}

keel::f64 RngContext::nextNormal() noexcept
{
    return stream_.next_normal();
}

void RngContext::shuffle() noexcept
{
    stream_.shuffle();
}

Value RngContext::state(keel::Allocator *mr) const
{
    auto blob = stream_.serialize_state(mr);
    auto s = Value::structure(mr);
    s.field("Type")  = Value::fromString("twister", mr);
    s.field("State") = Value::fromString(blob, mr);
    return s;
}

void RngContext::restore(const Value &st)
{
    if (!st.isStruct()) {
        throw Error("rng: state must be a struct from rng()",
                    0, 0, "rng", "", "numkit:rng:notStruct");
    }
    if (!st.hasField("State")) {
        throw Error("rng: state struct missing .State field",
                    0, 0, "rng", "", "numkit:rng:noStateField");
    }
    const auto &blob = st.field("State");
    if (!blob.isText()) {
        throw Error("rng: .State must be a char array",
                    0, 0, "rng", "", "numkit:rng:badState");
    }
    if (stream_.deserialize_state(blob.toString()).is_err()) {
        throw Error("rng: malformed or invalid state blob",
                    0, 0, "rng", "", "numkit:rng:badState");
    }
}

Value rand(RngContext &rng, keel::usize rows, keel::usize cols, keel::usize pages, keel::Allocator *mr)
{
    auto m = (pages > 0u) ? Value::matrix3d(rows, cols, pages, ValueType::DOUBLE, mr)
                          : Value::matrix(rows, cols, ValueType::DOUBLE, mr);
    rng.fillUniform(keel::MutArrayRef<keel::f64>(m.doubleDataMut(), m.numel()));
    return m;
}

Value randn(RngContext &rng, keel::usize rows, keel::usize cols, keel::usize pages, keel::Allocator *mr)
{
    auto m = (pages > 0u) ? Value::matrix3d(rows, cols, pages, ValueType::DOUBLE, mr)
                          : Value::matrix(rows, cols, ValueType::DOUBLE, mr);
    rng.fillNormal(keel::MutArrayRef<keel::f64>(m.doubleDataMut(), m.numel()));
    return m;
}

Value randND(RngContext &rng, keel::ArrayRef<keel::usize> dims, keel::Allocator *mr)
{
    auto m = Value::matrixND(dims.data(), keel::as<keel::i32>(dims.size()), ValueType::DOUBLE, mr);
    rng.fillUniform(keel::MutArrayRef<keel::f64>(m.doubleDataMut(), m.numel()));
    return m;
}

Value randnND(RngContext &rng, keel::ArrayRef<keel::usize> dims, keel::Allocator *mr)
{
    auto m = Value::matrixND(dims.data(), keel::as<keel::i32>(dims.size()), ValueType::DOUBLE, mr);
    rng.fillNormal(keel::MutArrayRef<keel::f64>(m.doubleDataMut(), m.numel()));
    return m;
}

namespace {

Value makeIntMatrix(RngContext &rng, keel::i64 lo, keel::i64 hi, keel::usize rows, keel::usize cols,
                    keel::usize pages, keel::Allocator *mr)
{
    auto m = (pages > 0u) ? Value::matrix3d(rows, cols, pages, ValueType::DOUBLE, mr)
                          : Value::matrix(rows, cols, ValueType::DOUBLE, mr);
    if (keel::random::fill_uniform_int_f64(
            rng.session(), lo, hi, keel::MutArrayRef<keel::f64>(m.doubleDataMut(), m.numel())).is_err()) {
        throw Error("randi: low bound must be <= high bound",
                    0, 0, "randi", "", "numkit:randi:badRange");
    }
    return m;
}

} // namespace

Value randi(RngContext &rng, keel::i64 imax, keel::Allocator *mr)
{
    keel::f64 v = 0.0;
    if (keel::random::fill_uniform_int_f64(rng.session(), 1, imax, keel::MutArrayRef<keel::f64>(&v, 1u)).is_err()) {
        throw Error("randi: low bound must be <= high bound",
                    0, 0, "randi", "", "numkit:randi:badRange");
    }
    return Value::scalar(v, mr);
}

Value randi(RngContext &rng, keel::i64 imax, keel::usize rows, keel::usize cols, keel::usize pages, keel::Allocator *mr)
{
    return makeIntMatrix(rng, 1, imax, rows, cols, pages, mr);
}

Value randi(RngContext &rng, keel::i64 imin, keel::i64 imax, keel::usize rows, keel::usize cols, keel::usize pages, keel::Allocator *mr)
{
    return makeIntMatrix(rng, imin, imax, rows, cols, pages, mr);
}

Value randperm(RngContext &rng, keel::usize n, keel::Allocator *mr)
{
    auto r = Value::matrixUninit(1u, n, ValueType::DOUBLE, mr);
    if (n == 0u) return r;
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    keel::random::randperm_sort_1based(
        rng.session(), keel::MutArrayRef<keel::f64>(r.doubleDataMut(), n), scratch.allocator());
    return r;
}

Value randperm(RngContext &rng, keel::usize n, keel::usize k, keel::Allocator *mr)
{
    if (k > n) {
        throw Error("randperm: k must not exceed n",
                    0, 0, "randperm", "", "numkit:randperm:badK");
    }
    auto r = Value::matrixUninit(1u, k, ValueType::DOUBLE, mr);
    if (k == 0u) return r;
    keel::ArenaTemp scratch = keel::get_scratch(mr);
    (void)keel::random::randperm_k_1based(
        rng.session(), n, k, keel::MutArrayRef<keel::f64>(r.doubleDataMut(), k), scratch.allocator());
    return r;
}

void RngContext::fillNormal(keel::MutArrayRef<keel::f64> dst, keel::f64 sigma) noexcept
{
    keel::random::fill_session_normal(stream_, dst, sigma);
}

void RngContext::fillComplexNormal(keel::MutArrayRef<keel::c64> dst, keel::f64 sigma) noexcept
{
    keel::random::fill_complex_normal(stream_, dst, sigma);
}

void RngContext::fillUniform(keel::MutArrayRef<keel::f64> dst) noexcept
{
    keel::random::fill_session_uniform(stream_, dst);
}

void RngContext::fillRes53(keel::MutArrayRef<keel::f64> dst) noexcept
{
    keel::random::fill_res53(stream_, dst);
}

void RngContext::fillRes53Seeded(keel::u32 seed, keel::MutArrayRef<keel::f64> dst) noexcept
{
    keel::random::fill_res53_seeded(seed, dst);
}

void RngContext::fillRayleighCN01(keel::MutArrayRef<keel::c64> dst) noexcept
{
    keel::random::fill_rayleigh_cn01(stream_, dst);
}

} // namespace numkit::sys
