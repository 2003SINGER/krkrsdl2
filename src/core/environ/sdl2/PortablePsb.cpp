// Optional reader for plain PSB scene data. No script evaluation.
#include "tjsCommHead.h"
#include "StorageIntf.h"
#include "tjsArray.h"
#include "tjsDictionary.h"
#include "CharacterSet.h"
#include "pack/psb.h"
#include <memory>
#include <cmath>

namespace {
using Value = artc::PsbValue;

tjs_string Wide(const std::string &text)
{
    tjs_string result;
    TVPUtf8ToUtf16(result, text);
    return result;
}

tTJSVariant Convert(const Value &v)
{
    switch (v.type) {
    case Value::String: return tTJSVariant(Wide(v.string).c_str());
    case Value::Boolean: return tTJSVariant(int(v.number != 0));
    case Value::Number:
        if (std::abs(v.number) < 9007199254740992. && std::floor(v.number) == v.number)
            return tTJSVariant(tjs_int64(v.number));
        return tTJSVariant(v.number);
    case Value::Array:
    case Value::Object: break;
    default: return tTJSVariant();
    }
    auto *obj = v.type == Value::Array ? TJSCreateArrayObject() : TJSCreateDictionaryObject();
    tTJSVariant result(obj, obj);
    obj->Release();
    tjs_int index = 0;
    for (const auto &item : v.array) {
        auto child = Convert(item);
        obj->PropSetByNum(TJS_MEMBERENSURE, index++, &child, obj);
    }
    for (const auto &entry : v.object) {
        auto child = Convert(entry.second);
        obj->PropSet(TJS_MEMBERENSURE | TJS_IGNOREPROP, Wide(entry.first).c_str(), nullptr, &child, obj);
    }
    return result;
}

class Reader final : public tTJSDispatch {
public:
    tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32, const tjs_char *name, tjs_uint32 *,
        tTJSVariant *result, tjs_int count, tTJSVariant **args, iTJSDispatch2 *) override
    {
        if (name) return TJS_E_MEMBERNOTFOUND;
        if (count != 1) return TJS_E_BADPARAMCOUNT;
        std::unique_ptr<tTJSBinaryStream> stream(TVPCreateStream(ttstr(*args[0])));
        auto size = stream->GetSize();
        if (size < 40 || size > 64 * 1024 * 1024) return TJS_E_INVALIDPARAM;
        std::vector<uint8_t> buf(size);
        stream->ReadBuffer(buf.data(), size);
        if (memcmp(buf.data(), "PSB\0", 4) || buf[6] || buf[7]) return TJS_E_INVALIDPARAM;
        artc::PsbDocument doc;
        std::string error;
        if (!artc::DecodePsb(buf, doc, error)) return TJS_E_INVALIDPARAM;
        if (result) *result = Convert(doc.root);
        return TJS_S_OK;
    }
};
}

void RegisterPortablePsb(iTJSDispatch2 *global)
{
    auto *reader = new Reader;
    tTJSVariant value(reader);
    reader->Release();
    global->PropSet(TJS_MEMBERENSURE, TJS_W("readPortablePSB"), nullptr, &value, global);
}
