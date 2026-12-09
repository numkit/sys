// src/containers_builtins.cpp
//
// Builtin registration for cell, struct, dictionary, and containers.Map operations.

#include <numkit/sys/containers.hpp>

#include <keel/core.h>
#include <keel/format.h>
#include <keel/memory.h>
#include <keel/ref.h>
#include <keel/string.h>

#include <numkit/sys/bind.hpp>
#include <numkit/value/argcheck.hpp>
#include <numkit/value/datatypes.hpp>
#include <numkit/value/error.hpp>

namespace numkit::sys {
namespace {

keel::Allocator *ctxAlloc(CallContext &ctx) noexcept
{
    return ctx.engine ? ctx.engine->allocator() : nullptr;
}

Value isfieldOp(const Value &s, const Value &f, keel::Allocator *mr) { return numkit::isfield(s, f, mr); }
Value rmfieldOp(const Value &s, const Value &f, keel::Allocator *mr) { return numkit::rmfield(s, f, mr); }

void fnCell(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargout(nargout, 1u, "cell");
    if (!outs.empty()) outs[0] = numkit::cell(args, ctxAlloc(ctx));
}

void fnMat2cell(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 2u, "mat2cell");
    argcheck::checkNargout(nargout, 1u, "mat2cell");
    if (!outs.empty()) outs[0] = numkit::mat2cell(args[0], args.slice(1u), ctxAlloc(ctx));
}

void fnDeal(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &)
{
    argcheck::checkNargin(args.size(), 1u, "deal");
    if (args.size() == 1u) {
        for (keel::usize i = 0u; i < nargout && i < outs.size(); ++i)
            outs[i] = args[0];
        return;
    }
    const keel::usize n = keel::min(nargout, args.size());
    for (keel::usize i = 0u; i < n && i < outs.size(); ++i)
        outs[i] = args[i];
}

void fnCelldisp(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value>, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 1u, 2u, "celldisp");
    argcheck::checkNargout(nargout, 0u, "celldisp");
    const Value &c = args[0];
    if (!c.isCell())
        throw Error("celldisp: input must be a cell", 0, 0, "celldisp", "", "numkit:celldisp:notCell");
    const keel::String name = (args.size() >= 2u) ? args[1].toString() : keel::String::from("ans");
    for (keel::usize i = 0u; i < c.numel(); ++i) {
        if (ctx.engine) {
            ctx.engine->outputText(keel::format("{}{{{}}} =\n", name, i + 1u).as_ref());
            keel::String disp = c.cellAt(i).formatDisplay("");
            disp.push_back('\n');
            ctx.engine->outputText(disp.as_ref());
        }
    }
}

void fnStruct(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargout(nargout, 1u, "struct");
    if (!outs.empty()) {
        outs[0] = args.empty() ? numkit::structure(ctxAlloc(ctx))
                               : numkit::structure(args, ctxAlloc(ctx));
    }
}

void fnGetfield(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 2u, "getfield");
    argcheck::checkNargout(nargout, 1u, "getfield");
    if (!outs.empty()) outs[0] = numkit::getfieldChain(args[0], args.slice(1u), ctxAlloc(ctx));
}

void fnSetfield(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 3u, "setfield");
    argcheck::checkNargout(nargout, 1u, "setfield");
    if (!outs.empty()) outs[0] = numkit::setfieldChain(args[0], args.slice(1u), ctxAlloc(ctx));
}

void fnOrderfields(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 1u, 2u, "orderfields");
    argcheck::checkNargout(nargout, 2u, "orderfields");
    const keel::usize want = keel::min(keel::max(nargout, keel::usize{1u}), outs.size());
    const Value orderArg = (args.size() >= 2u) ? args[1] : Value{};
    numkit::orderfields(args[0], orderArg, keel::MutArrayRef<Value>(outs.data(), want), ctxAlloc(ctx));
}

void fnLookup(keel::ArrayRef<Value> args, keel::usize nargout, keel::MutArrayRef<Value> outs, CallContext &ctx)
{
    argcheck::checkNargin(args.size(), 2u, 4u, "lookup");
    argcheck::checkNargout(nargout, 1u, "lookup");
    Value fallback;
    if (args.size() == 3u) {
        fallback = args[2];
    } else if (args.size() == 4u) {
        if (!args[2].isText() || !args[2].asStringRef().equals_ignore_ascii_case("FallbackValue"))
            throw Error("lookup: expected 'FallbackValue' option", 0, 0, "lookup", "", "numkit:lookup:badOption");
        fallback = args[3];
    }
    if (!outs.empty()) outs[0] = containers::lookup(args[0], args[1], fallback, ctxAlloc(ctx));
}

} // namespace

void registerContainerBuiltins(PluginContext &ctx)
{
    static constexpr BuiltinEntry kCellStructEntries[] = {
        {"cell",        &fnCell},
        entryN<"num2cell", 1u, 2u, &numkit::num2cell>(),
        entry<"cell2mat", &numkit::cell2mat>(),
        {"mat2cell",    &fnMat2cell},
        entry<"iscellstr", &numkit::iscellstr>(),
        entry<"cellstr", &numkit::cellstr>(),
        {"deal",        &fnDeal},
        {"celldisp",    &fnCelldisp},
        {"struct",      &fnStruct},
        entry<"fieldnames", &numkit::fieldnames>(),
        entry<"isfield", &isfieldOp>(),
        entry<"rmfield", &rmfieldOp>(),
        {"getfield",    &fnGetfield},
        {"setfield",    &fnSetfield},
        {"orderfields", &fnOrderfields},
        entry<"struct2cell", &numkit::struct2cell>(),
        entryN<"cell2struct", 2u, 3u, &numkit::cell2struct>(),
    };
    ctx.registerFunctions("", keel::ArrayRef<BuiltinEntry>(kCellStructEntries));

    registerDictionaryAndMapClasses(ctx);

    static constexpr BuiltinEntry kDictMapEntries[] = {
        entry<"numEntries", &containers::numEntries>(),
        entry<"isconfigured", &containers::isconfigured>(),
        entry<"isConfigured", &containers::isconfigured>(),
        entryN<"entries", 1u, 2u, &containers::entries>(),
        entry<"keys", &containers::keys>(),
        entry<"values", &containers::values>(),
        entry<"isKey", &containers::isKey>(),
        entry<"insert", &containers::insert>(),
        entry<"remove", &containers::remove>(),
        {"lookup", &fnLookup},
    };
    ctx.registerFunctions("", keel::ArrayRef<BuiltinEntry>(kDictMapEntries));
}

} // namespace numkit::sys
