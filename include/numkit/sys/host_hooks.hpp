// include/numkit/sys/host_hooks.hpp
//
// Host/engine callback & operator hook signatures shared across PluginContext
// and L1+ modules without pulling core engine headers into L0.
#pragma once

#include <keel/core.h>
#include <keel/function_ref.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <numkit/value/value.hpp>

namespace numkit::sys {

using BinaryOpFn = Value (*)(const Value &, const Value &, keel::Allocator *);
using UnaryOpFn = Value (*)(const Value &, keel::Allocator *);
using MtimesTransposedFn = Value (*)(const Value &, keel::u8, const Value &, keel::u8, keel::Allocator *);
using MtimesAccumulateFn = Value (*)(Value &, bool, const Value &, keel::u8, const Value &, keel::u8, keel::Allocator *);

struct HelpItem {
    const char *name;
    const char *signature;
    const char *summary;
};

} // namespace numkit::sys

namespace numkit {

using sys::BinaryOpFn;
using sys::UnaryOpFn;
using sys::MtimesTransposedFn;
using sys::MtimesAccumulateFn;
using sys::HelpItem;

} // namespace numkit
