// scriptsEx compatibility helpers for the portable KAG build.
//
// KAGEX / TextRender scripts use Scripts.isNullContext() and
// Scripts.getObjectContext() from the Windows scriptsEx plugin.  They inspect
// the closure context (ObjThis) of a TJS function object.  The TJS2 runtime
// exposes that through tTJSVariant::AsObjectClosureNoAddRef().ObjThis, so we
// can provide the two queries without the plugin.
#include "tjsCommHead.h"
#include "tjsVariant.h"
#include "tjsDictionary.h"
#include "tjsArray.h"
#include "StorageIntf.h"
#include "CharacterSet.h"
#include <string>
#include <vector>
#ifndef _WIN32
#include <dirent.h>
#include <sys/stat.h>
#endif


namespace {

// Normalize the in-archive part of a path: forward slashes and a trailing '/'
// for non-empty directories.
ttstr NormalizeInner(const ttstr &src)
{
	ttstr out;
	const tjs_char *p = src.c_str();
	for (; *p; p++) out += (*p == TJS_W('\\')) ? TJS_W('/') : *p;
	if (out.GetLen() > 0 && out.c_str()[out.GetLen() - 1] != TJS_W('/')) out += TJS_W("/");
	// XP3 archive item names are stored in lower case and the engine's auto
	// path table is case-insensitive. Match that convention here.
	out.ToLowerCase();
	return out;
}

bool ListArchiveDirectory(const ttstr &archivename, const ttstr &inner, std::vector<ttstr> &entries)
{
	tTVPArchive *arc = nullptr;
	try { arc = TVPOpenArchive(archivename); } catch (...) { arc = nullptr; }
	if (!arc) {
		ttstr placed = TVPGetPlacedPath(archivename);
		if (!placed.IsEmpty()) {
			try { arc = TVPOpenArchive(placed); } catch (...) { arc = nullptr; }
		}
	}
	if (!arc) return false;
	const ttstr prefix = NormalizeInner(inner);
	tjs_int idx = arc->GetFirstIndexStartsWith(prefix);
	bool ok = false;
	ttstr last;
	if (idx != -1) {
		const tjs_int count = (tjs_int)arc->GetCount();
		for (tjs_int i = idx; i < count; i++) {
			ttstr name = arc->GetName(i);
			if (!name.StartsWith(prefix)) break;
			ok = true;
			const tjs_char *rest = name.c_str() + prefix.GetLen();
			const tjs_char *slash = TJS_strchr(rest, TJS_W('/'));
			ttstr entry;
			if (slash) {
				entry = ttstr(rest, (int)(slash - rest));
				entry += TJS_W("/");
			} else {
				entry = ttstr(rest);
			}
			if (entry.GetLen() > 0 && entry != last) {
				entries.push_back(entry);
				last = entry;
			}
		}
	}
	arc->Release();
	return ok;
}

#ifndef _WIN32
static std::string NarrowLocal(const ttstr &name)
{
	std::string out;
	TVPUtf16ToUtf8(out, name.AsStdString());
	return out;
}
bool ListLocalDirectory(const ttstr &name, std::vector<ttstr> &entries)
{
	ttstr local(name);
	TVPGetLocalName(local);
	std::string localstr = NarrowLocal(local);
	DIR *dir = opendir(localstr.c_str());
	if (!dir) return false;
	struct dirent *ent;
	while ((ent = readdir(dir)) != nullptr) {
		if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
		ttstr n(ent->d_name);
		ttstr full = local;
		if (full.GetLen() > 0 && full.c_str()[full.GetLen() - 1] != TJS_W('/')) full += TJS_W("/");
		full += n;
		struct stat st;
		if (stat(NarrowLocal(full).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) n += TJS_W("/");
		entries.push_back(n);
	}
	closedir(dir);
	return true;
}
#endif

bool ListDirectory(const ttstr &path, std::vector<ttstr> &entries)
{
	const tjs_char *gt = TJS_strchr(path.c_str(), TJS_W('>'));
	if (gt) {
		ttstr archive(path.c_str(), (int)(gt - path.c_str()));
		ttstr inner(gt + 1);
		return ListArchiveDirectory(archive, inner, entries);
	}
#ifndef _WIN32
	return ListLocalDirectory(path, entries);
#else
	return false;
#endif
}

bool IsDirectory(const ttstr &path)
{
	if (path.GetLen() == 0) return false;
	const tjs_char *gt = TJS_strchr(path.c_str(), TJS_W('>'));
	if (gt) {
		ttstr archive(path.c_str(), (int)(gt - path.c_str()));
		ttstr inner(gt + 1);
		std::vector<ttstr> entries;
		return ListArchiveDirectory(archive, inner, entries);
	}
#ifndef _WIN32
	ttstr local(path);
	TVPGetLocalName(local);
	struct stat st;
	return stat(NarrowLocal(local).c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#else
	return false;
#endif
}

class DirList final : public tTJSDispatch {
public:
	tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32, const tjs_char *name, tjs_uint32 *,
		tTJSVariant *result, tjs_int count, tTJSVariant **args, iTJSDispatch2 *) override
	{
		if (name) return TJS_E_MEMBERNOTFOUND;
		if (count < 1) return TJS_E_BADPARAMCOUNT;
		std::vector<ttstr> entries;
		try { ListDirectory(ttstr(*args[0]), entries); } catch (...) {}
		iTJSDispatch2 *array = TJSCreateArrayObject();
		for (size_t i = 0; i < entries.size(); i++) {
			tTJSVariant v(entries[i].c_str());
			array->PropSetByNum(TJS_MEMBERENSURE, (tjs_int)i, &v, array);
		}
		if (result) *result = tTJSVariant(array, array);
		array->Release();
		return TJS_S_OK;
	}
};

class IsExistentDirectory final : public tTJSDispatch {
public:
	tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32, const tjs_char *name, tjs_uint32 *,
		tTJSVariant *result, tjs_int count, tTJSVariant **args, iTJSDispatch2 *) override
	{
		if (name) return TJS_E_MEMBERNOTFOUND;
		if (count < 1) return TJS_E_BADPARAMCOUNT;
		bool isdir = false;
		try { isdir = IsDirectory(ttstr(*args[0])); } catch (...) { isdir = false; }
		if (result) *result = tTJSVariant(isdir ? 1 : 0);
		return TJS_S_OK;
	}
};

} // namespace

namespace {

class IsNullContext final : public tTJSDispatch {
public:
	tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32, const tjs_char *name, tjs_uint32 *,
		tTJSVariant *result, tjs_int count, tTJSVariant **args, iTJSDispatch2 *) override
	{
		if (name) return TJS_E_MEMBERNOTFOUND;
		if (count < 1) return TJS_E_BADPARAMCOUNT;
		bool isNull = true;
		if (args[0] && args[0]->Type() == tvtObject)
			isNull = args[0]->AsObjectClosureNoAddRef().ObjThis == nullptr;
		if (result) *result = tTJSVariant(isNull ? 1 : 0);
		return TJS_S_OK;
	}
};

class GetObjectContext final : public tTJSDispatch {
public:
	tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32, const tjs_char *name, tjs_uint32 *,
		tTJSVariant *result, tjs_int count, tTJSVariant **args, iTJSDispatch2 *) override
	{
		if (name) return TJS_E_MEMBERNOTFOUND;
		if (count < 1) return TJS_E_BADPARAMCOUNT;
		if (result) {
			*result = tTJSVariant();
			if (args[0] && args[0]->Type() == tvtObject) {
				iTJSDispatch2 *ctx = args[0]->AsObjectClosureNoAddRef().ObjThis;
				if (ctx) *result = tTJSVariant(ctx, ctx);
			}
		}
		return TJS_S_OK;
	}
};

void SetFunction(iTJSDispatch2 *global, const tjs_char *name, tTJSDispatch *impl)
{
	tTJSVariant value(impl);
	impl->Release();
	global->PropSet(TJS_MEMBERENSURE, name, nullptr, &value, global);
}

} // namespace

void RegisterPortableScripts(iTJSDispatch2 *global)
{
	if (!global) return;
	SetFunction(global, TJS_W("_portableIsNullContext"), new IsNullContext);
	SetFunction(global, TJS_W("_portableGetObjectContext"), new GetObjectContext);
	SetFunction(global, TJS_W("_portableDirlist"), new DirList);
	SetFunction(global, TJS_W("_portableIsExistentDirectory"), new IsExistentDirectory);
}
