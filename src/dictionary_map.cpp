// src/dictionary_map.cpp
//
// Key-value container classes (`dictionary` value semantics and `containers.Map`
// handle semantics) plus the C++ API in `numkit::sys::containers`.

#include <numkit/sys/containers.hpp>

#include <keel/algo.h>
#include <keel/arena.h>
#include <keel/array.h>
#include <keel/core.h>
#include <keel/format.h>
#include <keel/ref.h>
#include <keel/smart_ptr.h>
#include <keel/string.h>

#include <numkit/value/error.hpp>
#include <numkit/value/object.hpp>
#include <numkit/value/table_payload.hpp>

namespace numkit::sys {
namespace {

inline constexpr const char *kKVPayloadClass = "numkit.sys.KVPayload";

struct KVPayload final : NativePayload {
    enum KeyKind : keel::u8 { None = 0u, Str = 1u, Num = 2u };
    KeyKind keyKind = None;
    keel::Array<keel::String> skeys;
    keel::Array<keel::f64> nkeys;
    keel::Array<Value> vals;
    bool configured = false;
    keel::String keyType, valType;

    explicit KVPayload(keel::Allocator *alloc = keel::default_allocator())
        : skeys(alloc), nkeys(alloc), vals(alloc)
        , keyType(keel::String::from("char", alloc)), valType(keel::String::from("any", alloc)) {}

    keel::Arc<NativePayload> clone(keel::Allocator *alloc = nullptr) const override
    {
        keel::Allocator *res = alloc ? alloc : keel::default_allocator();
        auto copy = keel::make_arc_in<KVPayload>(res, res);
        copy->keyKind = keyKind; copy->skeys = skeys.clone(res); copy->nkeys = nkeys.clone(res);
        copy->vals = vals.clone(res); copy->configured = configured;
        copy->keyType = keyType.clone(res); copy->valType = valType.clone(res);
        return copy;
    }

    keel::StringRef concreteClassName() const noexcept override { return kKVPayloadClass; }
    keel::usize count() const noexcept { return vals.size(); }

    keel::i32 find(const Value &key) const
    {
        if (keyKind == Str && key.isText()) {
            const keel::StringRef s = key.asStringRef();
            for (keel::usize i = 0u; i < skeys.size(); ++i) if (skeys[i] == s) return keel::as<keel::i32>(i);
        } else if (keyKind == Num && (key.isNumeric() || key.isLogical())) {
            const keel::f64 d = key.toScalar();
            for (keel::usize i = 0u; i < nkeys.size(); ++i) if (nkeys[i] == d) return keel::as<keel::i32>(i);
        }
        return -1;
    }

    void put(const Value &key, const Value &val)
    {
        if (keyKind == None) {
            keyKind = (key.isNumeric() || key.isLogical()) ? Num : Str;
            keyType.assign((keyKind == Num) ? "double" : "char");
        }
        const keel::i32 idx = find(key);
        if (idx >= 0) { vals[keel::as<keel::usize>(idx)] = val; return; }
        if (keyKind == Str) skeys.push_back(key.toString()); else nkeys.push_back(key.toScalar());
        vals.push_back(val);
        configured = true;
        valType.assign(mtypeName(val.type()));
    }
};

const KVPayload *requireConst(const Value &m)
{
    if (const auto *st = m.objectStateConst(); st && st->native && st->native->concreteClassName() == kKVPayloadClass)
        return static_cast<const KVPayload *>(st->native.get());
    throw Error("expected a containers.Map or dictionary", 0, 0, "containers", "", "numkit:containers:invalidObject");
}

KVPayload *requireMut(Value &m)
{
    if (auto *st = m.objectStateMut(); st && st->native && st->native->concreteClassName() == kKVPayloadClass)
        return static_cast<KVPayload *>(st->native.get());
    throw Error("expected a containers.Map or dictionary", 0, 0, "containers", "", "numkit:containers:invalidObject");
}

void extractSeq(const Value &v, keel::Array<Value> &out, keel::Allocator *mr)
{
    if (v.isCell())        for (keel::usize i = 0u; i < v.numel(); ++i) out.push_back(v.cellAt(i));
    else if (v.isString()) for (keel::usize i = 0u; i < v.numel(); ++i) out.push_back(Value::stringScalar(v.stringElemRef(i), mr));
    else if (v.isChar())   out.push_back(v);
    else                   for (keel::usize i = 0u; i < v.numel(); ++i) out.push_back(v.elemAt(i, mr));
}

keel::Array<keel::usize> outputOrder(const Value &m, const KVPayload *p, keel::Allocator *mr)
{
    keel::Array<keel::usize> idx(mr); idx.resize(p->count());
    keel::iota(idx.begin(), idx.end(), keel::usize{0u});
    if (m.objectClassNameRef() == "containers.Map")
        keel::sort(idx.begin(), idx.end(), [&](keel::usize a, keel::usize b) { return (p->keyKind == KVPayload::Num) ? (p->nkeys[a] < p->nkeys[b]) : (p->skeys[a] < p->skeys[b]); });
    return idx;
}

Value keyAt(const KVPayload *p, keel::usize idx, keel::Allocator *mr) { return (p->keyKind == KVPayload::Num) ? Value::scalar(p->nkeys[idx], mr) : Value::stringScalar(p->skeys[idx].as_ref(), mr); }

Value makeContainer(keel::StringRef cls, bool isHandle, keel::Allocator *mr)
{
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    auto st = keel::make_arc_in<ObjectState>(a, a);
    st->native = keel::make_arc_in<KVPayload>(a, a);
    return Value::object(cls, keel::move(st), isHandle, a);
}

keel::Allocator *ctxAlloc(CallContext &ctx) noexcept { return ctx.engine ? ctx.engine->allocator() : nullptr; }

} // namespace

namespace containers {

Value makeDictionary(keel::Allocator *mr) { return makeContainer("dictionary", false, mr); }
Value makeDictionary(const Value &ksArg, const Value &vsArg, keel::Allocator *mr) { return insert(makeDictionary(mr), ksArg, vsArg, mr); }
Value makeContainersMap(keel::Allocator *mr) { return makeContainer("containers.Map", true, mr); }

Value makeContainersMap(keel::ArrayRef<Value> args, keel::Allocator *mr)
{
    Value m = makeContainersMap(mr);
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    const bool isOpts = args.size() >= 2u && args[0].isText() && args[0].numel() == 1u &&
                        (args[0].asStringRef() == "KeyType" || args[0].asStringRef() == "ValueType");
    if (args.size() >= 2u && !isOpts) {
        keel::ArenaTemp scratch = keel::get_scratch(a);
        keel::Array<Value> ks(scratch.allocator()), vs(scratch.allocator());
        extractSeq(args[0], ks, a); extractSeq(args[1], vs, a);
        for (keel::usize i = 0u; i < ks.size() && i < vs.size(); ++i) set(m, ks[i], vs[i]);
    } else if (isOpts) {
        KVPayload *p = requireMut(m);
        for (keel::usize i = 0u; i + 1u < args.size(); i += 2u) {
            if (args[i].asStringRef() == "KeyType") p->keyType.assign(args[i + 1u].asStringRef());
            else if (args[i].asStringRef() == "ValueType") p->valType.assign(args[i + 1u].asStringRef());
        }
    }
    return m;
}

void set(Value &m, const Value &key, const Value &val) { requireMut(m)->put(key, val); }

Value get(const Value &m, const Value &key)
{
    const KVPayload *p = requireConst(m);
    const keel::i32 idx = p->find(key);
    if (idx < 0) throw Error("the specified key is not present in this container", 0, 0, "lookup", "", "numkit:dictionary:keyNotFound");
    return p->vals[keel::as<keel::usize>(idx)];
}

Value insert(const Value &m, const Value &keysArg, const Value &valsArg, keel::Allocator *mr)
{
    Value out = m;
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    keel::ArenaTemp scratch = keel::get_scratch(a);
    keel::Array<Value> ks(scratch.allocator()), vs(scratch.allocator());
    extractSeq(keysArg, ks, a); extractSeq(valsArg, vs, a);
    if (ks.size() != vs.size()) {
        if (vs.size() == 1u) vs.resize(ks.size(), vs[0]);
        else throw Error("insert: keys and values must match in number", 0, 0, "insert", "", "numkit:dictionary:sizeMismatch");
    }
    for (keel::usize i = 0u; i < ks.size(); ++i) set(out, ks[i], vs[i]);
    return out;
}

void removeInPlace(Value &m, const Value &key)
{
    KVPayload *p = requireMut(m);
    const keel::i32 idx = p->find(key);
    if (idx < 0) return;
    const keel::usize uidx = keel::as<keel::usize>(idx);
    if (p->keyKind == KVPayload::Num) p->nkeys.remove_at(uidx); else p->skeys.remove_at(uidx);
    p->vals.remove_at(uidx);
}

Value remove(const Value &m, const Value &keysArg, keel::Allocator *mr)
{
    Value out = m;
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    keel::ArenaTemp scratch = keel::get_scratch(a);
    keel::Array<Value> ks(scratch.allocator());
    extractSeq(keysArg, ks, a);
    for (keel::usize i = 0u; i < ks.size(); ++i) removeInPlace(out, ks[i]);
    return out;
}

Value lookup(const Value &m, const Value &keysArg, const Value &fallback, keel::Allocator *mr)
{
    const KVPayload *p = requireConst(m);
    auto getOrFallback = [&](const Value &k) -> Value {
        const keel::i32 idx = p->find(k);
        if (idx >= 0) return p->vals[keel::as<keel::usize>(idx)];
        if (!fallback.isUnset()) return fallback;
        throw Error("lookup: specified key is not present in dictionary", 0, 0, "lookup", "", "numkit:dictionary:keyNotFound");
    };
    if (!keysArg.isCell() && (keysArg.isChar() || keysArg.numel() == 1u)) return getOrFallback(keysArg);
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    keel::ArenaTemp scratch = keel::get_scratch(a);
    keel::Array<Value> ks(scratch.allocator()), res(scratch.allocator());
    extractSeq(keysArg, ks, a); res.reserve(ks.size());
    bool allDouble = !ks.empty();
    for (keel::usize i = 0u; i < ks.size(); ++i) {
        Value v = getOrFallback(ks[i]);
        if (!v.isScalar() || v.type() != ValueType::DOUBLE) allDouble = false;
        res.push_back(keel::move(v));
    }
    const keel::usize r = keysArg.dims().rows(), c = keysArg.dims().cols();
    Value out = allDouble ? Value::matrix(r, c, ValueType::DOUBLE, a) : Value::cell(r, c, a);
    for (keel::usize i = 0u; i < res.size(); ++i) {
        if (allDouble) out.doubleDataMut()[i] = res[i].toScalar(); else out.cellAt(i) = keel::move(res[i]);
    }
    return out;
}

Value keys(const Value &m, keel::Allocator *mr)
{
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    const KVPayload *p = requireConst(m);
    const auto ord = outputOrder(m, p, a);
    if (m.objectClassNameRef() == "containers.Map") {
        Value c = Value::cell(1u, p->count(), a);
        for (keel::usize i = 0u; i < ord.size(); ++i)
            c.cellAt(i) = (p->keyKind == KVPayload::Num) ? Value::scalar(p->nkeys[ord[i]], a) : Value::fromString(p->skeys[ord[i]].as_ref(), a);
        return c;
    }
    if (p->keyKind == KVPayload::Num) {
        Value v = Value::matrix(p->count(), 1u, ValueType::DOUBLE, a);
        for (keel::usize i = 0u; i < ord.size(); ++i) v.doubleDataMut()[i] = p->nkeys[ord[i]];
        return v;
    }
    Value v = Value::stringArray(p->count(), 1u, a);
    for (keel::usize i = 0u; i < ord.size(); ++i) v.stringElemSet(i, p->skeys[ord[i]].as_ref());
    return v;
}

Value values(const Value &m, keel::Allocator *mr)
{
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    const KVPayload *p = requireConst(m);
    const auto ord = outputOrder(m, p, a);
    if (m.objectClassNameRef() == "containers.Map") {
        Value c = Value::cell(1u, p->count(), a);
        for (keel::usize i = 0u; i < ord.size(); ++i) c.cellAt(i) = p->vals[ord[i]];
        return c;
    }
    bool allNum = !p->vals.empty();
    for (const auto &v : p->vals) if (!(v.isScalar() && v.type() == ValueType::DOUBLE)) allNum = false;
    Value out = allNum ? Value::matrix(p->count(), 1u, ValueType::DOUBLE, a) : Value::cell(p->count(), 1u, a);
    for (keel::usize i = 0u; i < ord.size(); ++i) {
        if (allNum) out.doubleDataMut()[i] = p->vals[ord[i]].toScalar(); else out.cellAt(i) = p->vals[ord[i]];
    }
    return out;
}

Value entries(const Value &m, const Value &format, keel::Allocator *mr)
{
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    const KVPayload *p = requireConst(m);
    const auto ord = outputOrder(m, p, a);
    const keel::StringRef fmt = (!format.isUnset() && !format.isEmpty() && format.isText()) ? format.asStringRef() : keel::StringRef("table");
    if (fmt == "cell") {
        const keel::usize n = ord.size();
        Value c = Value::cell(n, 2u, a);
        for (keel::usize i = 0u; i < n; ++i) { c.cellAt(i) = keyAt(p, ord[i], a); c.cellAt(n + i) = p->vals[ord[i]]; }
        return c;
    }
    if (fmt == "struct") {
        Value s = Value::structArray(ord.size(), 1u, a);
        for (keel::usize i = 0u; i < ord.size(); ++i) { s.setField(i, "Key", keyAt(p, ord[i], a)); s.setField(i, "Value", p->vals[ord[i]]); }
        return s;
    }
    if (fmt == "table") {
        auto tp = keel::make_arc_in<TablePayload>(a, a);
        tp->nrows = p->count();
        tp->varNames.push_back(keel::String::from("Key", a)); tp->varNames.push_back(keel::String::from("Value", a));
        tp->cols.push_back(keys(m, a)); tp->cols.push_back(values(m, a));
        return makeTableValue(keel::move(tp), a);
    }
    throw Error("entries: format must be 'table', 'struct', or 'cell'", 0, 0, "entries", "", "numkit:entries:badFormat");
}

bool hasKey(const Value &m, const Value &key) { return requireConst(m)->find(key) >= 0; }

Value isKey(const Value &m, const Value &keysArg, keel::Allocator *mr)
{
    keel::Allocator *a = mr ? mr : keel::default_allocator();
    if (!keysArg.isCell() && (keysArg.isChar() || keysArg.numel() == 1u)) return Value::logicalScalar(hasKey(m, keysArg), a);
    keel::ArenaTemp scratch = keel::get_scratch(a);
    keel::Array<Value> ks(scratch.allocator());
    extractSeq(keysArg, ks, a);
    Value out = Value::matrix(keysArg.dims().rows(), keysArg.dims().cols(), ValueType::LOGICAL, a);
    for (keel::usize i = 0u; i < ks.size(); ++i) out.logicalDataMut()[i] = hasKey(m, ks[i]) ? keel::u8{1u} : keel::u8{0u};
    return out;
}

keel::usize count(const Value &m) { return requireConst(m)->count(); }
Value numEntries(const Value &m, keel::Allocator *mr) { return Value::scalar(keel::as<keel::f64>(count(m)), mr); }
Value isconfigured(const Value &m, keel::Allocator *mr) { return Value::logicalScalar(requireConst(m)->configured, mr); }

} // namespace containers

void registerDictionaryAndMapClasses(PluginContext &ctx)
{
    keel::Allocator *clsAlloc = ctx.allocator();
    auto put = [clsAlloc](BuiltinClass &cls, const char *name, ObjectMethod fn) { cls.methods.put(keel::String::from(name, clsAlloc), keel::move(fn)); };
    auto subsrefFn = [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value> o, CallContext &) {
        if (a.empty()) throw Error("key subscript required"); if (!o.empty()) o[0] = containers::get(s, a[0]);
    };
    auto subsasgnFn = [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value>, CallContext &) {
        if (a.size() < 2u) throw Error("key and value required for assignment"); containers::set(s, a[0], a[a.size() - 1u]);
    };
    auto mKeys = [](Value &s, keel::ArrayRef<Value>, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (!o.empty()) o[0] = containers::keys(s, ctxAlloc(c)); };
    auto mVals = [](Value &s, keel::ArrayRef<Value>, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (!o.empty()) o[0] = containers::values(s, ctxAlloc(c)); };
    auto mIsKey = [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (a.empty()) throw Error("isKey: key required"); if (!o.empty()) o[0] = containers::isKey(s, a[0], ctxAlloc(c)); };
    auto mCount = [](Value &s, keel::ArrayRef<Value>, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (!o.empty()) o[0] = containers::numEntries(s, ctxAlloc(c)); };
    auto mRemove = [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (a.empty()) throw Error("remove: key required"); Value r = containers::remove(s, a[0], ctxAlloc(c)); if (!o.empty()) o[0] = keel::move(r); };

    if (!ctx.findClass("dictionary")) {
        BuiltinClass dict; dict.name = keel::String::from("dictionary", clsAlloc); dict.isHandle = false;
        dict.construct = [](keel::ArrayRef<Value> a, CallContext &c) -> Value { return (a.size() >= 2u) ? containers::makeDictionary(a[0], a[1], ctxAlloc(c)) : containers::makeDictionary(ctxAlloc(c)); };
        dict.subsref = subsrefFn; dict.subsasgn = subsasgnFn;
        put(dict, "numEntries", mCount); put(dict, "isKey", mIsKey); put(dict, "keys", mKeys); put(dict, "values", mVals); put(dict, "remove", mRemove);
        put(dict, "entries", [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (!o.empty()) o[0] = containers::entries(s, a.empty() ? Value{} : a[0], ctxAlloc(c)); });
        put(dict, "insert", [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (a.size() < 2u) throw Error("dictionary.insert: key and value required"); if (!o.empty()) o[0] = containers::insert(s, a[0], a[1], ctxAlloc(c)); });
        put(dict, "lookup", [](Value &s, keel::ArrayRef<Value> a, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (a.empty()) throw Error("dictionary.lookup: key required"); if (!o.empty()) o[0] = containers::lookup(s, a[0], a.size() >= 3u ? a[2] : Value{}, ctxAlloc(c)); });
        auto mCfg = [](Value &s, keel::ArrayRef<Value>, keel::usize, keel::MutArrayRef<Value> o, CallContext &c) { if (!o.empty()) o[0] = containers::isconfigured(s, ctxAlloc(c)); };
        put(dict, "isConfigured", mCfg); put(dict, "isconfigured", mCfg);
        dict.dispText = [](const Value &self) -> keel::String { const KVPayload *p = requireConst(self); return keel::format("  dictionary ({} --> {}) with {} entries:\n", (p->keyKind == KVPayload::Num) ? "double" : "string", p->valType, p->count()); };
        ctx.registerClass(keel::move(dict));
    }
    if (!ctx.findClass("containers.Map")) {
        BuiltinClass cm; cm.name = keel::String::from("containers.Map", clsAlloc); cm.isHandle = true;
        for (const char *pn : {"Count", "KeyType", "ValueType"}) cm.propNames.push_back(keel::String::from(pn, clsAlloc));
        cm.construct = [](keel::ArrayRef<Value> args, CallContext &cctx) -> Value { return containers::makeContainersMap(args, ctxAlloc(cctx)); };
        cm.subsref = subsrefFn; cm.subsasgn = subsasgnFn;
        put(cm, "keys", mKeys); put(cm, "values", mVals); put(cm, "isKey", mIsKey); put(cm, "length", mCount); put(cm, "remove", mRemove);
        cm.propGet = [](const Value &self, keel::StringRef name, Value &out, CallContext &c) -> bool {
            const KVPayload *p = requireConst(self); keel::Allocator *mr = ctxAlloc(c);
            if (name == "Count") { out = Value::scalar(keel::as<keel::f64>(p->count()), mr); return true; }
            if (name == "KeyType" || name == "ValueType") { out = Value::fromString((name == "KeyType" ? p->keyType : p->valType).as_ref(), mr); return true; }
            return false;
        };
        cm.dispText = [](const Value &self) -> keel::String { const KVPayload *p = requireConst(self); return keel::format("  Map with properties:\n\n        Count: {}\n      KeyType: {}\n    ValueType: {}\n", p->count(), p->keyType, p->valType); };
        ctx.registerClass(keel::move(cm));
    }
}

} // namespace numkit::sys
