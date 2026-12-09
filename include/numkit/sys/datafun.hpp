// include/numkit/sys/datafun.hpp
//
// L0 tensor reductions, cumulative scans, discrete differences, logical
// reductions, and grid generators over `numkit::Value`.
#pragma once

#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/tuple.h>

#include <numkit/sys/reductions.hpp>
#include <numkit/value/value.hpp>

namespace numkit::sys {

// ── Arithmetic Reductions ────────────────────────────────────────────────
[[nodiscard]] Value sum(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value sum(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value sum(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

[[nodiscard]] Value prod(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value prod(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value prod(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

[[nodiscard]] Value mean(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value mean(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value mean(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

// ── Extrema Reductions ───────────────────────────────────────────────────
keel::Tuple<Value, Value> max(const Value &x, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value> max(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value max(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value> maxOmitNan(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value maxOmitNanBinary(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
void max(const Value &a, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

keel::Tuple<Value, Value> min(const Value &x, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value> min(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value min(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value> minOmitNan(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value minOmitNanBinary(const Value &a, const Value &b, keel::Allocator *mr = nullptr);
void min(const Value &a, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

keel::Tuple<Value, Value> bounds(const Value &x, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value> bounds(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
void bounds(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

// ── Cumulative Scans & Differences ───────────────────────────────────────
[[nodiscard]] Value cumsum(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cumsum(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cumsum(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

[[nodiscard]] Value cumprod(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cumprod(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cumprod(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

[[nodiscard]] Value cummax(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cummax(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
void cummax(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

[[nodiscard]] Value cummin(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value cummin(const Value &x, keel::i32 dim, keel::Allocator *mr = nullptr);
void cummin(const Value &x, keel::ArrayRef<Value> opts, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

[[nodiscard]] Value diff(const Value &x, keel::Allocator *mr = nullptr);
[[nodiscard]] Value diff(const Value &x, keel::i32 n, keel::i32 dim = 0, keel::Allocator *mr = nullptr);
[[nodiscard]] Value diff(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

// ── Logical Reductions ───────────────────────────────────────────────────
[[nodiscard]] Value anyOf(const Value &x, keel::i32 dim = 0, keel::Allocator *mr = nullptr);
[[nodiscard]] Value allOf(const Value &x, keel::i32 dim = 0, keel::Allocator *mr = nullptr);
[[nodiscard]] Value any(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);
[[nodiscard]] Value all(const Value &x, keel::ArrayRef<Value> opts, keel::Allocator *mr = nullptr);

// ── Grid Generators ──────────────────────────────────────────────────────
[[nodiscard]] Value linspace(keel::f64 a, keel::f64 b, keel::usize n = 100u, keel::Allocator *mr = nullptr);
[[nodiscard]] Value linspace(const Value &d1, const Value &d2, const Value &n = Value(), keel::Allocator *mr = nullptr);
[[nodiscard]] Value logspace(keel::f64 a, keel::f64 b, keel::usize n = 50u, keel::Allocator *mr = nullptr);
[[nodiscard]] Value logspace(const Value &d1, const Value &d2, const Value &n = Value(), keel::Allocator *mr = nullptr);

keel::Tuple<Value, Value> meshgrid(const Value &x, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value> meshgrid(const Value &x, const Value &y, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value, Value> meshgrid(const Value &x, const Value &y, const Value &z, keel::Allocator *mr = nullptr);
void meshgrid(const Value &x, const Value &y, const Value &z, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

keel::Tuple<Value, Value> ndgrid(const Value &x, const Value &y, keel::Allocator *mr = nullptr);
keel::Tuple<Value, Value, Value> ndgrid(const Value &x, const Value &y, const Value &z, keel::Allocator *mr = nullptr);
void ndgrid(const Value &x0, keel::ArrayRef<Value> more, keel::MutArrayRef<Value> outs, keel::Allocator *mr = nullptr);

} // namespace numkit::sys
