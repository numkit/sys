// include/numkit/sys/plugin.hpp
//
// numkit::PluginContext — the plugin boundary protocol for NumKit modules.
#pragma once

#include <numkit/value/value.hpp>
#include <numkit/value/object.hpp>
#include <numkit/value/error.hpp>
#include <numkit/sys/process.hpp>
#include <numkit/sys/fs_context.hpp>
#include <numkit/sys/aot_module.hpp>
#include <numkit/sys/host_hooks.hpp>

#include <keel/array.h>
#include <keel/function.h>
#include <keel/function_ref.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#ifndef NUMKIT_PLUGIN_ABI_VERSION
#  define NUMKIT_PLUGIN_ABI_VERSION 3
#endif

#if !defined(NUMKIT_PLUGIN_EXPORT)
  #if defined(_WIN32) || defined(__CYGWIN__)
    #if defined(NUMKIT_PLUGIN_BUILD)
      #define NUMKIT_PLUGIN_EXPORT __declspec(dllexport)
    #else
      #define NUMKIT_PLUGIN_EXPORT
    #endif
  #else
    #if defined(__GNUC__) && __GNUC__ >= 4
      #define NUMKIT_PLUGIN_EXPORT __attribute__((visibility("default")))
    #else
      #define NUMKIT_PLUGIN_EXPORT
    #endif
  #endif
#endif

namespace numkit {

namespace sys {
class RngContext;
class SystemProvider;
}
using sys::RngContext;

class PluginContext;
class Environment;
struct CallContext;

// Signature of pure stateless builtin function pointers registered into the engine.
// Capturing lambdas are intentionally disallowed at registration time.
using BuiltinFn = void (*)(keel::ArrayRef<Value> args,
                           keel::usize nargout,
                           keel::MutArrayRef<Value> outs,
                           CallContext &ctx);

struct BuiltinEntry {
    keel::StringRef name;
    BuiltinFn       fn;
    keel::i32       maxOut = -1;
};

using OpaqueFnPtr = void (*)();

using HostCallbackFn = void (*)(OpaqueFnPtr fnPtr,
                                void *userData,
                                keel::ArrayRef<Value> args,
                                keel::usize nargout,
                                keel::MutArrayRef<Value> outs,
                                CallContext &ctx);

// Type-erased runtime callable returned by findExternal() / resolve().
using ExternalFunc = keel::SmallFunction<void(keel::ArrayRef<Value> args,
                                              keel::usize nargout,
                                              keel::MutArrayRef<Value> outs,
                                              CallContext &ctx), 32>;

// PluginContext: host interface passed to numkit_plugin_init.
// Inherited by HostPluginContext in the host engine.
class PluginContext {
public:
    virtual ~PluginContext() = default;
    virtual keel::u32 abiVersion() const noexcept { return NUMKIT_PLUGIN_ABI_VERSION; }
    virtual keel::Allocator *allocator() const noexcept = 0;
    virtual void registerFunction(keel::StringRef ns, keel::StringRef name, BuiltinFn fn) = 0;
    virtual void registerFunction(keel::StringRef name, BuiltinFn fn) = 0;
    virtual void registerFunctionArity(keel::StringRef ns, keel::StringRef name, keel::i32 maxOut) {
        keel::unused(ns); keel::unused(name); keel::unused(maxOut);
    }
    virtual void registerFunctionArity(keel::StringRef name, keel::i32 maxOut) {
        keel::unused(name); keel::unused(maxOut);
    }
    void registerFunctions(keel::StringRef ns, keel::ArrayRef<BuiltinEntry> entries,
                           ExportScope scope = ExportScope::NamespaceOnly) {
        if (scope == ExportScope::CoreBuiltin && !ns.empty()) {
            for (const auto &e : entries)
                registerCoreFunction(ns, e.name, e.fn, e.maxOut);
            return;
        }
        for (const auto &e : entries) {
            registerFunction(ns, e.name, e.fn);
            if (e.maxOut >= 0)
                registerFunctionArity(ns, e.name, e.maxOut);
        }
    }
    void registerFunctions(keel::ArrayRef<BuiltinEntry> entries) {
        for (const auto &e : entries) {
            registerFunction(e.name, e.fn);
            if (e.maxOut >= 0)
                registerFunctionArity(e.name, e.maxOut);
        }
    }
    virtual void registerHostCallback(keel::StringRef ns, keel::StringRef name,
                                      HostCallbackFn fn, OpaqueFnPtr targetFn,
                                      void *userData) = 0;
    virtual Value callFunctionHandle(const Value &handle, keel::ArrayRef<Value> args, Environment *env = nullptr) {
        keel::unused(handle); keel::unused(args); keel::unused(env);
        return Value();
    }
    virtual keel::Array<Value> callFunctionHandleMulti(const Value &handle, keel::ArrayRef<Value> args, keel::usize nargout, Environment *env = nullptr) {
        keel::unused(handle); keel::unused(args); keel::unused(nargout); keel::unused(env);
        return keel::Array<Value>(allocator());
    }
    keel::Array<Value> callFunctionHandleWithExtra(const Value &handle,
                                                   const Value &firstArg,
                                                   keel::ArrayRef<Value> extraArgs,
                                                   keel::usize nargout = 1u,
                                                   Environment *env = nullptr)
    {
        if (extraArgs.empty()) {
            return callFunctionHandleMulti(handle, keel::ArrayRef<Value>(&firstArg, 1u), nargout, env);
        }
        keel::Array<Value> args(allocator());
        args.reserve(1u + extraArgs.size());
        args.push_back(firstArg);
        for (keel::usize i = 0u; i < extraArgs.size(); ++i) {
            args.push_back(extraArgs[i]);
        }
        return callFunctionHandleMulti(handle, args.as_ref(), nargout, env);
    }
    keel::f64 callFunctionHandleRealScalar(const Value &handle,
                                           keel::ArrayRef<keel::f64> x,
                                           keel::usize shapeRows,
                                           keel::usize shapeCols,
                                           keel::ArrayRef<Value> extraArgs,
                                           keel::StringRef callerName = "evalfn",
                                           Environment *env = nullptr)
    {
        Value xVal;
        if (x.size() == 1u && shapeRows == 1u && shapeCols == 1u) {
            xVal = Value::scalar(x[0], allocator());
        } else {
            xVal = Value::matrixUninit(shapeRows, shapeCols, ValueType::DOUBLE, allocator());
            if (!x.empty()) {
                keel::mem_copy(xVal.dataMut<keel::f64>(), x.data(), x.size() * sizeof(keel::f64));
            }
        }
        const auto outs = callFunctionHandleWithExtra(handle, xVal, extraArgs, 1u, env);
        if (outs.empty() || !outs[0].isNumeric() || outs[0].isComplex()) {
            throw Error(keel::format_small<192>(
                "{}: objective function must return a real numeric scalar.", callerName).c_str());
        }
        return outs[0].toScalar();
    }
    void callFunctionHandleInto(const Value &handle,
                                keel::ArrayRef<Value> args,
                                keel::ArrayRef<Value> extraArgs,
                                keel::MutArrayRef<Value> outs,
                                Environment *env = nullptr)
    {
        keel::Array<Value> res;
        if (extraArgs.empty()) {
            res = callFunctionHandleMulti(handle, args, outs.size(), env);
        } else {
            keel::Array<Value> full(allocator());
            full.reserve(args.size() + extraArgs.size());
            for (keel::usize i = 0u; i < args.size(); ++i) {
                full.push_back(args[i]);
            }
            for (keel::usize i = 0u; i < extraArgs.size(); ++i) {
                full.push_back(extraArgs[i]);
            }
            res = callFunctionHandleMulti(handle, full.as_ref(), outs.size(), env);
        }
        const keel::usize n = keel::min(outs.size(), res.size());
        for (keel::usize i = 0u; i < n; ++i) {
            outs[i] = keel::move(res[i]);
        }
    }

    virtual sys::ProcessResult runProcess(keel::StringRef command) {
        return sys::runProcess(command, allocator());
    }

    virtual sys::RngContext &rng() = 0;
    virtual const FsContext *fsContextPtr() const noexcept { return nullptr; }
    virtual FsContext *fsContextMutPtr() noexcept { return nullptr; }
    virtual FsContext::ResolvedPath resolvePath(keel::StringRef userPath) const = 0;
    virtual void registerBuiltinMSource(keel::StringRef src) { keel::unused(src); }
    virtual void registerBuiltinClassSource(keel::StringRef src) { keel::unused(src); }
    virtual void outputText(keel::StringRef text) { keel::unused(text); }
    virtual void clearScreen() {}
    virtual void syncEnv(Environment *env) { keel::unused(env); }
    virtual Environment *callerEnv(keel::usize depth = 0u) const noexcept {
        keel::unused(depth);
        return nullptr;
    }
    virtual void forEachEnvVar(Environment *env,
                               keel::FunctionRef<void(keel::StringRef, const Value &)> fn) const {
        keel::unused(env); keel::unused(fn);
    }
    virtual const Value *getEnvVar(Environment *env, keel::StringRef name) const {
        keel::unused(env); keel::unused(name);
        return nullptr;
    }
    virtual void setEnvVar(Environment *env, keel::StringRef name, Value val) {
        keel::unused(env); keel::unused(name); keel::unused(val);
    }
    using BinaryOpFn = sys::BinaryOpFn;
    using UnaryOpFn = sys::UnaryOpFn;
    using MtimesTransposedFn = sys::MtimesTransposedFn;
    using MtimesAccumulateFn = sys::MtimesAccumulateFn;
    using HelpItem = sys::HelpItem;
    virtual void registerBinaryOpFn(keel::StringRef op, BinaryOpFn fn) { keel::unused(op); keel::unused(fn); }
    virtual void registerUnaryOpFn(keel::StringRef op, UnaryOpFn fn) { keel::unused(op); keel::unused(fn); }
    virtual void registerGemmFastPaths(MtimesTransposedFn transFn, MtimesAccumulateFn accFn) {
        keel::unused(transFn); keel::unused(accFn);
    }
    virtual void registerHelpTopic(keel::StringRef category, keel::StringRef title,
                                   bool isToolbox, keel::ArrayRef<HelpItem> items) {
        keel::unused(category); keel::unused(title); keel::unused(isToolbox); keel::unused(items);
    }
    virtual void registerPausableLoop(keel::StringRef name, sys::PausableLoopPlanner planner) {
        keel::unused(name); keel::unused(planner);
    }
    virtual void registerMatFileInspector(sys::MatFileInspectFn fn) { keel::unused(fn); }
    virtual sys::MatFileInspectFn matFileInspector() const noexcept { return nullptr; }
    virtual const ExternalFunc *findExternal(keel::StringRef name, const Environment *env = nullptr) const {
        keel::unused(name); keel::unused(env);
        return nullptr;
    }
    virtual void registerClass(BuiltinClass cls) { keel::unused(cls); }
    virtual const BuiltinClass *findClass(keel::StringRef name) const {
        keel::unused(name);
        return nullptr;
    }
    virtual void assignToCaller(keel::i32 n, keel::StringRef name, Value val) {
        keel::unused(n); keel::unused(name); keel::unused(val);
    }
    // Extractor for commands that inject variables into the caller's scope
    // (e.g. `syms x y` / `syms f(t)`). Plugins declare such commands in their
    // manifest (`"varDeclCommands": [...]`) so the compiler can pre-allocate
    // registers without hardcoding plugin names.
    using VarDeclExtractor = keel::Function<void(keel::ArrayRef<keel::StringRef>,
                                                 keel::Array<keel::String> &)>;
    virtual void registerVarDeclCommand(keel::StringRef cmdName, VarDeclExtractor fn) {
        keel::unused(cmdName); keel::unused(fn);
    }

    // Cooperative execution cancellation & timeout checks for long-running
    // toolbox/plugin loops. Throws numkit::Error when cancelled or timed out.
    virtual void checkCancelled() const {}
    virtual bool isCancelRequested() const noexcept { return false; }
    virtual void notifyDrawnow(sys::DrawnowMode mode = sys::DrawnowMode::Full, bool allowCallbacks = true) {
        keel::unused(mode);
        keel::unused(allowCallbacks);
    }
    virtual void notifyIdleSlice() {}

    // Appended at end of vtable to preserve ABI v3 slot layout for existing plugins.
    virtual void registerCoreFunction(keel::StringRef ns, keel::StringRef name,
                                      BuiltinFn fn, keel::i32 maxOut = -1) {
        registerFunction(ns, name, fn);
        if (maxOut >= 0) registerFunctionArity(ns, name, maxOut);
        if (!ns.empty()) {
            registerFunction(name, fn);
            if (maxOut >= 0) registerFunctionArity(name, maxOut);
        }
    }
    virtual void registerAotModule(const sys::AotModuleView &mod) {
        keel::unused(mod);
    }
    virtual sys::SystemProvider *systemProviderPtr() const noexcept { return nullptr; }

    static void requireContext(PluginContext *ctx,
                               keel::StringRef callerName,
                               keel::Allocator *&mr)
    {
        if (!ctx) {
            throw Error(keel::format_small<192>(
                            "{}: null PluginContext for handle dispatch", callerName).c_str(),
                        0, 0, callerName, "",
                        keel::format_small<96>("numkit:{}:nullContext", callerName));
        }
        if (!mr) mr = ctx->allocator();
    }

    static void requireFuncHandle(const Value &fn,
                                  PluginContext *ctx,
                                  keel::StringRef callerName,
                                  keel::Allocator *&mr,
                                  keel::StringRef badFnTag = "fnType")
    {
        requireContext(ctx, callerName, mr);
        if (!fn.isFuncHandle()) {
            throw Error(keel::format_small<192>(
                            "{}: 1st argument must be a function handle", callerName).c_str(),
                        0, 0, callerName, "",
                        keel::format_small<96>("numkit:{}:{}", callerName, badFnTag));
        }
    }
};

struct CallContext
{
    PluginContext *engine{nullptr};
    Environment *env{nullptr};
};

} // namespace numkit

// Entry point types of every dynamic module:
// extern "C" NUMKIT_PLUGIN_EXPORT keel::u32 numkit_plugin_abi_version() noexcept;
// extern "C" NUMKIT_PLUGIN_EXPORT bool numkit_plugin_init(numkit::PluginContext &ctx);
typedef keel::u32 (*NumkitPluginAbiVersionFn)();
typedef bool (*NumkitPluginInitFn)(numkit::PluginContext &ctx);
