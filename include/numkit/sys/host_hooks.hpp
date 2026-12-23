// include/numkit/sys/host_hooks.hpp
//
// Host/engine callback & operator hook signatures shared across PluginContext
// and L1+ modules without pulling core engine headers into L0.
#pragma once

#include <keel/array.h>
#include <keel/core.h>
#include <keel/function.h>
#include <keel/function_ref.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>
#include <numkit/sys/fs_context.hpp>
#include <numkit/value/value.hpp>

namespace numkit::sys {

using BinaryOpFn = Value (*)(const Value &, const Value &, keel::Allocator *);
using UnaryOpFn = Value (*)(const Value &, keel::Allocator *);
using MtimesTransposedFn = Value (*)(const Value &, keel::u8, const Value &, keel::u8, keel::Allocator *);
using MtimesAccumulateFn = Value (*)(Value &, bool, const Value &, keel::u8, const Value &, keel::u8, keel::Allocator *);

struct HelpItem {
    keel::StringRef name;
    keel::StringRef signature;
    keel::StringRef summary;
};

struct PausableLoopPlan {
    Value handle;
    keel::usize count = 0u;
    keel::Function<keel::Array<Value>(keel::usize)> makeArgs;
    keel::Function<Value(keel::Array<Value> &)> pack;
};

using PausableLoopPlanner = keel::Function<bool(
    keel::ArrayRef<Value> args,
    keel::usize nargout,
    bool isUserCodeHandle,
    keel::Allocator *mr,
    PausableLoopPlan &outPlan)>;

struct MatVarInfo {
    keel::String name;
    Dims dims;
    keel::usize bytes = 0u;
    ValueType type = ValueType::DOUBLE;
    bool isComplex = false;

    MatVarInfo clone(keel::Allocator *alloc = nullptr) const
    {
        return MatVarInfo{name.clone(alloc), dims, bytes, type, isComplex};
    }
};

using MatFileInspectFn = bool (*)(const FsContext::ResolvedPath &rp,
                                  keel::Array<MatVarInfo> &outVars,
                                  keel::Allocator *mr);

enum class DrawnowMode : keel::u8 {
    Full = 0u,
    LimitRate = 1u,
    NoCallbacks = 2u,
};

using DrawnowHookFn = keel::Function<void(DrawnowMode mode, bool allowCallbacks)>;
using IdleSliceHookFn = keel::Function<void()>;
using CancelPollHookFn = keel::Function<bool()>;

} // namespace numkit::sys

namespace numkit {

using sys::BinaryOpFn;
using sys::UnaryOpFn;
using sys::MtimesTransposedFn;
using sys::MtimesAccumulateFn;
using sys::HelpItem;
using sys::PausableLoopPlan;
using sys::PausableLoopPlanner;
using sys::MatVarInfo;
using sys::MatFileInspectFn;
using sys::DrawnowMode;
using sys::DrawnowHookFn;
using sys::IdleSliceHookFn;
using sys::CancelPollHookFn;

} // namespace numkit
