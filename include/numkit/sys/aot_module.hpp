#pragma once
// include/numkit/sys/aot_module.hpp
//
// L0 ABI-v3-safe declarative AOT module contract shared by domain modules,
// dynamic plugins, Engine, and all language AOT/JIT backends.
// Zero STL headers, zero raw C types, zero callbacks across DLL boundaries.

#include <keel/array.h>
#include <keel/core.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

namespace numkit {

enum class ExportScope : keel::u8 {
    NamespaceOnly = 0u,
    CoreBuiltin   = 1u,
};

namespace sys {

using numkit::ExportScope;

enum class AotTypeTag : keel::u8 {
    Any = 0u,
    F64,
    F32,
    I64,
    Bool,
    Str,
    Void,
    MatF64,
    MatF32,
    MatC64,
    MatC32,
    MatI64,
    MatBool,
    MatRealOrComplexF64,
    ScalarNumeric,
};

using AotRetKind = AotTypeTag;

inline constexpr keel::u32 kAotCastAllArgsI64 = 0xFFFFFFFFu;

// Non-owning POD view types safe for constexpr tables and Plugin ABI v3 DLL boundaries.
struct AotNamedOptView {
    keel::StringRef name;
    keel::StringRef defaultCppExpr;
    keel::i32       posIndex  = -1;
    bool            castToI64 = false;
    AotTypeTag      typeTag   = AotTypeTag::Any;
};

struct AotFnView {
    keel::StringRef                 name;
    keel::i32                       minArgs       = 0;
    keel::i32                       maxArgs       = -1;
    AotTypeTag                      retKind       = AotTypeTag::Any;
    keel::StringRef                 cppFuncName;
    keel::u32                       i64ArgMask    = 0u;
    ExportScope                     scope         = ExportScope::NamespaceOnly;
    keel::ArrayRef<AotNamedOptView> namedOpts{};
    keel::ArrayRef<AotTypeTag>      paramTypes{};
    keel::ArrayRef<AotTypeTag>      extraRetKinds{};
    keel::u32                       structSize    = keel::as<keel::u32>(sizeof(AotFnView));
};

struct AotModuleView {
    keel::StringRef                 name;
    keel::ArrayRef<keel::StringRef> includes;
    keel::ArrayRef<keel::StringRef> includeDirs;
    keel::ArrayRef<keel::StringRef> linkLibs;
    keel::ArrayRef<keel::StringRef> wasiSrcDirs;
    keel::ArrayRef<AotFnView>       funcs;
    keel::u32                       structSize = keel::as<keel::u32>(sizeof(AotModuleView));
};

// Owning host-side descriptors stored inside Engine / passed to AOT & JIT backends.
struct AotNamedOptDef {
    keel::String name;
    keel::String defaultCppExpr;
    keel::i32    posIndex  = -1;
    bool         castToI64 = false;
    AotTypeTag   typeTag   = AotTypeTag::Any;

    AotNamedOptDef() noexcept = default;
    AotNamedOptDef(const AotNamedOptDef &o)
        : name(o.name.clone()),
          defaultCppExpr(o.defaultCppExpr.clone()),
          posIndex(o.posIndex),
          castToI64(o.castToI64),
          typeTag(o.typeTag) {}
    AotNamedOptDef &operator=(const AotNamedOptDef &o) {
        if (this != &o) {
            name = o.name.clone();
            defaultCppExpr = o.defaultCppExpr.clone();
            posIndex = o.posIndex;
            castToI64 = o.castToI64;
            typeTag = o.typeTag;
        }
        return *this;
    }
    AotNamedOptDef(AotNamedOptDef &&) noexcept = default;
    AotNamedOptDef &operator=(AotNamedOptDef &&) noexcept = default;
    ~AotNamedOptDef() noexcept = default;

    [[nodiscard]] AotNamedOptDef clone() const { return AotNamedOptDef(*this); }

    [[nodiscard]] static AotNamedOptDef fromView(const AotNamedOptView &v,
                                                   keel::Allocator *mr = nullptr) {
        keel::Allocator *alloc = mr ? mr : keel::default_allocator();
        AotNamedOptDef d;
        d.name = keel::String::from(v.name, alloc);
        d.defaultCppExpr = keel::String::from(v.defaultCppExpr, alloc);
        d.posIndex = v.posIndex;
        d.castToI64 = v.castToI64;
        d.typeTag = v.typeTag;
        return d;
    }
};

struct AotFnDef {
    keel::String                 name;
    keel::i32                    minArgs    = 0;
    keel::i32                    maxArgs    = -1;
    AotTypeTag                   retKind    = AotTypeTag::Any;
    keel::String                 cppFuncName;
    keel::u32                    i64ArgMask = 0u;
    ExportScope                  scope      = ExportScope::NamespaceOnly;
    keel::Array<AotNamedOptDef>  namedOpts;
    keel::Array<AotTypeTag>      paramTypes;
    keel::Array<AotTypeTag>      extraRetKinds;

    AotFnDef() noexcept = default;
    AotFnDef(const AotFnDef &o)
        : name(o.name.clone()),
          minArgs(o.minArgs),
          maxArgs(o.maxArgs),
          retKind(o.retKind),
          cppFuncName(o.cppFuncName.clone()),
          i64ArgMask(o.i64ArgMask),
          scope(o.scope),
          namedOpts(o.namedOpts.clone()),
          paramTypes(o.paramTypes.clone()),
          extraRetKinds(o.extraRetKinds.clone()) {}
    AotFnDef &operator=(const AotFnDef &o) {
        if (this != &o) {
            name = o.name.clone();
            minArgs = o.minArgs;
            maxArgs = o.maxArgs;
            retKind = o.retKind;
            cppFuncName = o.cppFuncName.clone();
            i64ArgMask = o.i64ArgMask;
            scope = o.scope;
            namedOpts = o.namedOpts.clone();
            paramTypes = o.paramTypes.clone();
            extraRetKinds = o.extraRetKinds.clone();
        }
        return *this;
    }
    AotFnDef(AotFnDef &&) noexcept = default;
    AotFnDef &operator=(AotFnDef &&) noexcept = default;
    ~AotFnDef() noexcept = default;

    [[nodiscard]] AotFnDef clone() const { return AotFnDef(*this); }

    [[nodiscard]] bool castsPosArgToI64(keel::usize idx) const noexcept {
        return idx < 32u && ((i64ArgMask & (1u << keel::as<keel::u32>(idx))) != 0u);
    }

    [[nodiscard]] bool acceptsArity(keel::usize nPos) const noexcept {
        const keel::i32 n = keel::as<keel::i32>(nPos);
        return n >= minArgs && (maxArgs < 0 || n <= maxArgs);
    }

    [[nodiscard]] static AotFnDef fromView(const AotFnView &v,
                                             keel::Allocator *mr = nullptr) {
        keel::Allocator *alloc = mr ? mr : keel::default_allocator();
        AotFnDef f;
        f.name = keel::String::from(v.name, alloc);
        f.minArgs = v.minArgs;
        f.maxArgs = v.maxArgs;
        f.retKind = v.retKind;
        f.cppFuncName = keel::String::from(v.cppFuncName, alloc);
        f.i64ArgMask = v.i64ArgMask;
        f.scope = v.scope;
        f.namedOpts.reserve(v.namedOpts.size());
        for (keel::usize i = 0u; i < v.namedOpts.size(); ++i)
            f.namedOpts.push_back(AotNamedOptDef::fromView(v.namedOpts[i], alloc));
        f.paramTypes.reserve(v.paramTypes.size());
        for (keel::usize i = 0u; i < v.paramTypes.size(); ++i)
            f.paramTypes.push_back(v.paramTypes[i]);
        f.extraRetKinds.reserve(v.extraRetKinds.size());
        for (keel::usize i = 0u; i < v.extraRetKinds.size(); ++i)
            f.extraRetKinds.push_back(v.extraRetKinds[i]);
        return f;
    }
};

struct AotModuleDef {
    keel::String              name;
    keel::Array<keel::String> includes;
    keel::Array<keel::String> includeDirs;
    keel::Array<keel::String> linkLibs;
    keel::Array<keel::String> wasiSrcDirs;
    keel::Array<AotFnDef>     funcs;
    bool                      isPlugin   = false;
    bool                      isIsolated = false;

    AotModuleDef() noexcept = default;
    AotModuleDef(const AotModuleDef &o)
        : name(o.name.clone()),
          includes(o.includes.clone()),
          includeDirs(o.includeDirs.clone()),
          linkLibs(o.linkLibs.clone()),
          wasiSrcDirs(o.wasiSrcDirs.clone()),
          funcs(o.funcs.clone()),
          isPlugin(o.isPlugin),
          isIsolated(o.isIsolated) {}
    AotModuleDef &operator=(const AotModuleDef &o) {
        if (this != &o) {
            name = o.name.clone();
            includes = o.includes.clone();
            includeDirs = o.includeDirs.clone();
            linkLibs = o.linkLibs.clone();
            wasiSrcDirs = o.wasiSrcDirs.clone();
            funcs = o.funcs.clone();
            isPlugin = o.isPlugin;
            isIsolated = o.isIsolated;
        }
        return *this;
    }
    AotModuleDef(AotModuleDef &&) noexcept = default;
    AotModuleDef &operator=(AotModuleDef &&) noexcept = default;
    ~AotModuleDef() noexcept = default;

    [[nodiscard]] AotModuleDef clone() const { return AotModuleDef(*this); }

    [[nodiscard]] const AotFnDef *findFn(keel::StringRef fnName) const noexcept {
        for (keel::usize i = 0u; i < funcs.size(); ++i) {
            if (funcs[i].name == fnName) return &funcs[i];
        }
        return nullptr;
    }

    [[nodiscard]] static AotModuleDef fromView(const AotModuleView &v,
                                                 keel::Allocator *mr = nullptr) {
        keel::Allocator *alloc = mr ? mr : keel::default_allocator();
        auto copyNonEmpty = [alloc](keel::ArrayRef<keel::StringRef> src,
                                    keel::Array<keel::String> &dst) {
            dst.reserve(src.size());
            for (keel::usize i = 0u; i < src.size(); ++i) {
                if (!src[i].empty()) dst.push_back(keel::String::from(src[i], alloc));
            }
        };
        AotModuleDef m;
        m.name = keel::String::from(v.name, alloc);
        copyNonEmpty(v.includes, m.includes);
        copyNonEmpty(v.includeDirs, m.includeDirs);
        copyNonEmpty(v.linkLibs, m.linkLibs);
        copyNonEmpty(v.wasiSrcDirs, m.wasiSrcDirs);
        m.funcs.reserve(v.funcs.size());
        for (keel::usize i = 0u; i < v.funcs.size(); ++i)
            m.funcs.push_back(AotFnDef::fromView(v.funcs[i], alloc));
        return m;
    }
};

} // namespace sys

} // namespace numkit
