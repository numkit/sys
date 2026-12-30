// include/numkit/sys/lite_context.hpp
//
// Engine-free `PluginContext` implementation for standalone toolbox execution.
// Depends ONLY on L0 (`numkit/value` and `numkit/sys`) — zero dependency on
// `numkit/engine` (no parser, AST, TreeWalker, or VM).
#pragma once

#include <numkit/sys/fs_context.hpp>
#include <numkit/sys/plugin.hpp>
#include <numkit/sys/system_provider.hpp>
#include <numkit/value/error.hpp>
#include <numkit/value/object.hpp>
#include <numkit/value/value.hpp>
#include <numkit/value/fn_handle.hpp>

#include <keel/array.h>
#include <keel/exception.h>
#include <keel/format.h>
#include <keel/hash_map.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/smart_ptr.h>
#include <keel/string.h>


namespace numkit::sys {

class LitePluginContext final : public PluginContext
{
public:
    explicit LitePluginContext(sys::RngContext *rng = nullptr,
                               keel::Allocator *alloc = keel::default_allocator())
        : rng_(rng)
        , alloc_(alloc ? alloc : keel::default_allocator())
        , qualifiedFuncs_(alloc_)
        , bareFuncs_(alloc_)
        , classes_(alloc_)
        , callerVars_(alloc_)
    {
        fs_.registerVirtualFS(keel::make_unique<NativeFS>());
    }

    ~LitePluginContext() override = default;

    LitePluginContext(const LitePluginContext &) = delete;
    LitePluginContext &operator=(const LitePluginContext &) = delete;
    LitePluginContext(LitePluginContext &&) = delete;
    LitePluginContext &operator=(LitePluginContext &&) = delete;

    void setRng(sys::RngContext *rng) noexcept { rng_ = rng; }

    keel::Allocator *allocator() const noexcept override { return alloc_; }

    void registerFunction(keel::StringRef ns, keel::StringRef name, BuiltinFn fn) override
    {
        if (name.empty() || !fn) return;
        registerDynamicInternal_(ns, name, ExternalFunc(fn));
    }

    void registerFunction(keel::StringRef name, BuiltinFn fn) override
    {
        if (name.empty() || !fn) return;
        registerDynamicInternal_("", name, ExternalFunc(fn));
    }

    void registerHostCallback(keel::StringRef ns, keel::StringRef name,
                              HostCallbackFn fn, OpaqueFnPtr targetFn,
                              void *userData) override
    {
        if (name.empty() || !fn) return;
        ExternalFunc cb([fn, targetFn, userData](keel::ArrayRef<Value> args,
                                               keel::usize nargout,
                                               keel::MutArrayRef<Value> outs,
                                               CallContext &ctx) {
            fn(targetFn, userData, args, nargout, outs, ctx);
        }, alloc_);
        registerDynamicInternal_(ns, name, keel::move(cb));
    }

    Value callFunctionHandle(const Value &handle, keel::ArrayRef<Value> args, Environment * /*env*/) override
    {
        auto res = callFunctionHandleMulti(handle, args, 1, nullptr);
        return res.empty() ? Value() : keel::move(res[0]);
    }

    keel::Array<Value> callFunctionHandleMulti(const Value &handle,
                                               keel::ArrayRef<Value> args,
                                               keel::usize nargout,
                                               Environment * /*env*/) override
    {
        keel::StringRef fnName;
        if (handle.isFuncHandle()) {
            fnName = fn_handle::nameRef(handle);
        } else if (handle.isChar() || handle.isString()) {
            fnName = handle.asStringRef();
        }
        if (fnName.empty() || fnName[0] == '@') {
            throw keel::Exception(
                "Anonymous source closures require Full Engine (numkit_engine_create)");
        }
        const ExternalFunc *fn = findExternal(fnName, nullptr);
        if (!fn) {
            throw keel::Exception(
                keel::format("Undefined function handle '{}'", fnName).c_str());
        }
        keel::usize actualOut = nargout == 0 ? 1 : nargout;
        keel::Array<Value> outs(alloc_);
        outs.resize(actualOut);
        CallContext ctx{this, nullptr};
        (*fn)(args, nargout, keel::MutArrayRef<Value>(outs.data(), outs.size()), ctx);
        return outs;
    }

    sys::RngContext &rng() override
    {
        if (!rng_) {
            throw keel::Exception("RngContext is not attached to this LitePluginContext");
        }
        return *rng_;
    }

    const FsContext *fsContextPtr() const noexcept override
    {
        return &fs_;
    }

    FsContext *fsContextMutPtr() noexcept override
    {
        return &fs_;
    }

    FsContext &fsContext() noexcept
    {
        return fs_;
    }

    void setSystemProvider(keel::UniquePtr<sys::SystemProvider> p) noexcept { sysProvider_ = keel::move(p); }
    sys::SystemProvider *systemProviderPtr() const noexcept override { return sysProvider_.get(); }

    FsContext::ResolvedPath resolvePath(keel::StringRef userPath) const override
    {
        return fs_.resolvePath(userPath);
    }

    const ExternalFunc *findExternal(keel::StringRef name,
                                     const Environment * /*env*/) const override
    {
        if (const auto *q = qualifiedFuncs_.get(name)) return q->get();
        if (const auto *b = bareFuncs_.get(name)) return b->get();
        return nullptr;
    }

    void registerClass(BuiltinClass cls) override
    {
        keel::String className = cls.name.clone(alloc_);
        const bool hasCtor = static_cast<bool>(cls.construct);
        classes_.put(className.clone(alloc_), keel::make_unique_in<BuiltinClass>(alloc_, keel::move(cls)));
        if (hasCtor && !bareFuncs_.contains(className)) {
            keel::StringRef nameRef = className;
            registerDynamicInternal_("", nameRef, ExternalFunc(
                [this, cname = keel::move(className)](keel::ArrayRef<Value> args,
                                                      keel::usize /*nargout*/,
                                                      keel::MutArrayRef<Value> outs,
                                                      CallContext &ctx) {
                    const BuiltinClass *c = this->findClass(cname);
                    if (c && c->construct && !outs.empty()) {
                        outs[0] = c->construct(args, ctx);
                    }
                }, alloc_));
        }
    }

    const BuiltinClass *findClass(keel::StringRef name) const override
    {
        const auto *it = classes_.get(name);
        return it ? it->get() : nullptr;
    }

    void assignToCaller(keel::i32 /*n*/, keel::StringRef name, Value val) override
    {
        callerVars_.put(keel::String(name, alloc_), keel::move(val));
    }

    const ExternalFunc *resolve(keel::StringRef ns, keel::StringRef name) const
    {
        if (!ns.empty()) {
            keel::SmallString<128> key;
            keel::format_into(key, "{}.{}", ns, name);
            if (const auto *q = qualifiedFuncs_.get(key.as_ref())) return q->get();
        }
        return findExternal(name, nullptr);
    }

    bool hasFunction(keel::StringRef ns, keel::StringRef name) const
    {
        return resolve(ns, name) != nullptr;
    }

    void invokeResolved(const ExternalFunc *fn,
                        keel::ArrayRef<Value> args,
                        keel::usize nargout,
                        keel::MutArrayRef<Value> outs)
    {
        if (!fn) {
            throw keel::Exception(keel::ErrorCode::InvalidArgument, "Null pre-resolved function pointer");
        }
        CallContext ctx{this, nullptr};
        (*fn)(args, nargout, outs, ctx);
    }

    void invoke(keel::StringRef ns,
                keel::StringRef name,
                keel::ArrayRef<Value> args,
                keel::usize nargout,
                keel::MutArrayRef<Value> outs)
    {
        CallContext ctx{this, nullptr};

        if (!args.empty() && args[0].isObject()) {
            const BuiltinClass *cls = findClass(objects::classNameRef(args[0]));
            if (cls) {
                if (const ObjectMethod *m = cls->methods.get(name); m && *m) {
                    Value selfCopy = args[0];
                    keel::ArrayRef<Value> rest = args.slice(1);
                    (*m)(selfCopy, rest, nargout, outs, ctx);
                    return;
                }
                if (const ObjectMethod *op = cls->ops.get(name); op && *op) {
                    Value selfCopy = args[0];
                    (*op)(selfCopy, args, nargout, outs, ctx);
                    return;
                }
            }
        }

        const ExternalFunc *fn = resolve(ns, name);
        if (!fn) {
            if (ns.empty()) {
                throw keel::Exception(keel::format("Undefined function '{}'", name).c_str());
            }
            throw keel::Exception(keel::format("Undefined function '{}.{}'", ns, name).c_str());
        }
        (*fn)(args, nargout, outs, ctx);
    }

    keel::String formatValue(const Value &v) const
    {
        if (!v.isObject()) return v.toString();
        const BuiltinClass *cls = findClass(objects::classNameRef(v));
        if (cls) {
            if (const ObjectMethod *charFn = cls->methods.get("char"); charFn && *charFn) {
                Value selfCopy = v;
                Value out;
                CallContext ctx{const_cast<LitePluginContext *>(this), nullptr};
                (*charFn)(selfCopy, keel::ArrayRef<Value>(), 1, keel::MutArrayRef<Value>(&out, 1), ctx);
                if (out.isChar() || out.isString()) {
                    return out.toString();
                }
            }
            if (cls->dispText) {
                keel::String s = cls->dispText(v);
                keel::StringRef r = s.as_ref();
                while (!r.empty() && (r.front() == ' ' || r.front() == '\n'))
                    r = r.substr(1);
                while (!r.empty() && (r.back() == ' ' || r.back() == '\n'))
                    r = r.substr(0, r.size() - 1);
                return keel::String(r, alloc_);
            }
        }
        return v.toString();
    }

private:
    void registerDynamicInternal_(keel::StringRef ns, keel::StringRef name, ExternalFunc func)
    {
        auto wrapped = keel::make_arc_in<ExternalFunc>(alloc_, wrapWithSelf(keel::move(func)));
        if (!ns.empty()) {
            qualifiedFuncs_.put(keel::format_alloc(alloc_, "{}.{}", ns, name), wrapped);
            keel::usize dot = ns.find('.');
            if (dot != keel::kInvalidIndex) {
                keel::StringRef topNs = ns.substr(0, dot);
                if (!topNs.empty()) {
                    qualifiedFuncs_.put(keel::format_alloc(alloc_, "{}.{}", topNs, name), wrapped);
                }
            }
        }
        bareFuncs_.put(keel::String(name, alloc_), keel::move(wrapped));
    }

    ExternalFunc wrapWithSelf(ExternalFunc func)
    {
        return ExternalFunc([this, fn = keel::move(func)](keel::ArrayRef<Value> args,
                                                          keel::usize nargout,
                                                          keel::MutArrayRef<Value> outs,
                                                          CallContext &ctx) {
            CallContext localCtx = ctx;
            localCtx.engine = this;
            fn(args, nargout, outs, localCtx);
        }, alloc_);
    }

    sys::RngContext *rng_;
    keel::Allocator *alloc_;
    FsContext fs_;
    keel::UniquePtr<sys::SystemProvider> sysProvider_;
    keel::HashMap<keel::String, keel::Arc<ExternalFunc>> qualifiedFuncs_;
    keel::HashMap<keel::String, keel::Arc<ExternalFunc>> bareFuncs_;
    keel::HashMap<keel::String, keel::UniquePtr<BuiltinClass>> classes_;
    keel::HashMap<keel::String, Value> callerVars_;
};

} // namespace numkit::sys
