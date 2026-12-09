// src/rng_context.cpp
//
// RngContext stream operations, state serialization, and random buffer fillers
// delegating directly to keel::random.

#include <numkit/sys/rng_context.hpp>

#include <keel/core.h>
#include <keel/memory.h>
#include <keel/random.h>
#include <keel/ref.h>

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
