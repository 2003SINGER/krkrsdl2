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
#include "LayerIntf.h"
#include "LayerBitmapIntf.h"
#include "MsgIntf.h"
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

// Port of layerExBTOA's Layer.clipAlphaRect.  KAG's affine layers use this
// Windows plugin method to multiply a layer's alpha by a source layer's
// alpha mask.  The native method lives here (rather than in the external/krkrz
// submodule) so the portable runtime carries the compatibility code itself.
//
// Arguments after the receiver:
//   dleft, dtop, src, sleft, stop, swidth, sheight, clear(optional)
//
// The destination is bounded by its current clip and image; the source is
// always its full main image (source clip is ignored, as in the plugin).
// Normal layers only change alpha; ltAddAlpha layers keep their premultiplied
// RGB in sync.  The source alpha is snapshotted before writing so self-overlap
// and assignImages-shared storage stay deterministic.
static tjs_error PortableClipAlphaRect(tjs_int numparams, tTJSVariant **param)
{
	if(numparams < 8) return TJS_E_BADPARAMCOUNT;

	tTJSNI_BaseLayer *dstlayer = nullptr;
	{
		tTJSVariantClosure dstclo = param[0]->AsObjectClosureNoAddRef();
		if(dstclo.Object)
		{
			if(TJS_FAILED(dstclo.Object->NativeInstanceSupport(TJS_NIS_GETINSTANCE,
				tTJSNC_Layer::ClassID, (iTJSNativeInstance**)&dstlayer)))
				dstlayer = nullptr;
		}
	}
	if(!dstlayer) TVPThrowExceptionMessage(TVPSpecifyLayerOrBitmap);

	tjs_int dx = (tjs_int)*param[1];
	tjs_int dy = (tjs_int)*param[2];
	tTJSVariantClosure clo = param[3]->AsObjectClosureNoAddRef();
	tTJSNI_BaseLayer *srclayer = nullptr;
	if(clo.Object)
	{
		if(TJS_FAILED(clo.Object->NativeInstanceSupport(TJS_NIS_GETINSTANCE,
			tTJSNC_Layer::ClassID, (iTJSNativeInstance**)&srclayer)))
			srclayer = nullptr;
	}
	if(!srclayer) TVPThrowExceptionMessage(TVPSpecifyLayerOrBitmap);
	tjs_int sx = (tjs_int)*param[4];
	tjs_int sy = (tjs_int)*param[5];
	tjs_int w = (tjs_int)*param[6];
	tjs_int h = (tjs_int)*param[7];
	if(w <= 0 || h <= 0) return TJS_E_INVALIDPARAM;

	bool clr = false;
	tjs_uint8 clrval = 0;
	if(numparams >= 9 && param[8]->Type() != tvtVoid)
	{
		const tjs_int n = (tjs_int)*param[8];
		clr = (n >= 0 && n < 256);
		clrval = (tjs_uint8)(n & 255);
	}

	tTVPBaseBitmap *dst = dstlayer->GetMainImage();
	tTVPBaseBitmap *src = srclayer->GetMainImage();
	if(!dst) TVPThrowExceptionMessage(TVPNotDrawableLayerType);
	if(!src) TVPThrowExceptionMessage(TVPSourceLayerHasNoImage);
	if(!dst->Is32BPP() || !src->Is32BPP())
		TVPThrowExceptionMessage(TVPInvalidOperationFor8BPP);

	// Destination region: the layer's current clip, clamped to its image.
	tjs_int dl = dstlayer->GetClipLeft();
	tjs_int dt = dstlayer->GetClipTop();
	tjs_int diw = dstlayer->GetClipWidth();
	tjs_int dih = dstlayer->GetClipHeight();
	const tjs_int dimw = (tjs_int)dst->GetWidth();
	const tjs_int dimh = (tjs_int)dst->GetHeight();
	if(dl < 0) { diw += dl; dl = 0; }
	if(dt < 0) { dih += dt; dt = 0; }
	if(diw > dimw - dl) diw = dimw - dl;
	if(dih > dimh - dt) dih = dimh - dt;
	if(diw <= 0 || dih <= 0) return TJS_S_OK;

	// Source region: full image (source clip does not participate).
	const tjs_int siw = (tjs_int)src->GetWidth();
	const tjs_int sih = (tjs_int)src->GetHeight();
	if(siw <= 0 || sih <= 0) return TJS_S_OK;

	// Make destination coordinates relative to the clip origin.
	dx -= dl;
	dy -= dt;

	// Same clipping order as layerExBTOA: source first, then destination.
	auto clip_area = [&]() -> bool
	{
		if(sx + w <= 0 || sy + h <= 0 || sx >= siw || sy >= sih) return true;
		if(sx < 0) { w += sx; dx -= sx; sx = 0; }
		if(sy < 0) { h += sy; dy -= sy; sy = 0; }
		tjs_int cut;
		if((cut = sx + w - siw) > 0) w -= cut;
		if((cut = sy + h - sih) > 0) h -= cut;
		if(dx + w <= 0 || dy + h <= 0 || dx >= diw || dy >= dih) return true;
		if(dx < 0) { w += dx; sx -= dx; dx = 0; }
		if(dy < 0) { h += dy; sy -= dy; dy = 0; }
		if((cut = dx + w - diw) > 0) w -= cut;
		if((cut = dy + h - dih) > 0) h -= cut;
		return w <= 0 || h <= 0;
	};
	const bool no_intersection = clip_area();

	const bool addalpha = dstlayer->GetType() == ltAddAlpha;
	const tjs_int dpitch = dst->GetPitchBytes();
	const tjs_int spitch = src->GetPitchBytes();
	const tjs_uint8 *sbase = (const tjs_uint8 *)src->GetScanLine(0);
	if(!sbase) TVPThrowExceptionMessage(TVPSourceLayerHasNoImage);

	// layerExBTOA's 8-bit alpha scaling for premultiplied (ltAddAlpha) layers.
	auto clip_add_alpha = [](tjs_uint32 pixel, tjs_uint32 alpha) -> tjs_uint32
	{
		const tjs_uint32 mask = 0xFF;
		if(!((~alpha) & mask)) return pixel;
		if(!(alpha & mask)) return 0;
		const tjs_uint32 col_a = ((pixel >> 24) & mask) * alpha;
		const tjs_uint32 col_r = ((pixel >> 16) & mask) * alpha;
		const tjs_uint32 col_g = ((pixel >> 8) & mask) * alpha;
		const tjs_uint32 col_b = (pixel & mask) * alpha;
		return (((col_a + (col_a >> 7)) >> 8) << 24) |
		       (((col_r + (col_r >> 7)) >> 8) << 16) |
		       (((col_g + (col_g >> 7)) >> 8) << 8) |
		       (((col_b + (col_b >> 7)) >> 8));
	};

	// When clear is requested for an empty intersection, the whole clip is
	// still cleared (clear=255 is a no-op for premultiplied layers).
	if(no_intersection)
	{
		if(!clr || (addalpha && clrval == 255)) return TJS_S_OK;
		tjs_uint8 *dbuf = (tjs_uint8 *)dst->GetScanLineForWrite((tjs_uint32)dt);
		if(!dbuf) TVPThrowExceptionMessage(TVPNotDrawableLayerType);
		dbuf += (size_t)dl * 4;
		for(tjs_int y = 0; y < dih; ++y)
		{
			tjs_uint8 *row = dbuf + (size_t)y * dpitch;
			if(addalpha)
			{
				for(tjs_int x = 0; x < diw; ++x)
				{
					tjs_uint32 *p = (tjs_uint32 *)(row + (size_t)x * 4);
					*p = clip_add_alpha(*p, clrval);
				}
			}
			else
			{
				for(tjs_int x = 0; x < diw; ++x)
					row[(size_t)x * 4 + 3] = clrval;
			}
		}
		dstlayer->SetImageModified(true);
		dstlayer->UpdateByScript(tTVPRect(dl, dt, dl + diw, dt + dih));
		return TJS_S_OK;
	}

	// Snapshot the source alpha mask before touching destination storage.
	std::vector<tjs_uint8> mask((size_t)w * (size_t)h);
	for(tjs_int y = 0; y < h; ++y)
	{
		const tjs_uint8 *srow = sbase + (size_t)(sy + y) * spitch +
			(size_t)sx * 4 + 3;
		for(tjs_int x = 0; x < w; ++x)
			mask[(size_t)y * w + x] = srow[(size_t)x * 4];
	}

	tjs_uint8 *dbuf = (tjs_uint8 *)dst->GetScanLineForWrite((tjs_uint32)dt);
	if(!dbuf) TVPThrowExceptionMessage(TVPNotDrawableLayerType);
	dbuf += (size_t)dl * 4;
	dstlayer->SetImageModified(true);

	auto clear_outside_normal = [&]()
	{
		for(tjs_int y = 0; y < dih; ++y)
		{
			tjs_uint8 *row = dbuf + (size_t)y * dpitch;
			if(y < dy || y >= dy + h)
			{
				for(tjs_int x = 0; x < diw; ++x)
					row[(size_t)x * 4 + 3] = clrval;
			}
			else
			{
				for(tjs_int x = 0; x < dx; ++x)
					row[(size_t)x * 4 + 3] = clrval;
				for(tjs_int x = dx + w; x < diw; ++x)
					row[(size_t)x * 4 + 3] = clrval;
			}
		}
	};

	auto clear_outside_addalpha = [&]()
	{
		for(tjs_int y = 0; y < dih; ++y)
		{
			tjs_uint8 *row = dbuf + (size_t)y * dpitch;
			for(tjs_int x = 0; x < diw; ++x)
			{
				if(y >= dy && y < dy + h && x >= dx && x < dx + w)
					continue;
				tjs_uint32 *p = (tjs_uint32 *)(row + (size_t)x * 4);
				*p = clip_add_alpha(*p, clrval);
			}
		}
	};

	if(addalpha)
	{
		if(clr && clrval < 255) clear_outside_addalpha();
		for(tjs_int y = 0; y < h; ++y)
		{
			tjs_uint8 *row = dbuf + (size_t)(dy + y) * dpitch;
			for(tjs_int x = 0; x < w; ++x)
			{
				tjs_uint32 *p = (tjs_uint32 *)(row + (size_t)(dx + x) * 4);
				*p = clip_add_alpha(*p, mask[(size_t)y * w + x]);
			}
		}
	}
	else
	{
		if(clr) clear_outside_normal();
		for(tjs_int y = 0; y < h; ++y)
		{
			tjs_uint8 *row = dbuf + (size_t)(dy + y) * dpitch;
			for(tjs_int x = 0; x < w; ++x)
			{
				tjs_uint8 *p = row + (size_t)(dx + x) * 4 + 3;
				const tjs_uint32 n = (tjs_uint32)(*p) *
					(tjs_uint32)mask[(size_t)y * w + x];
				*p = (tjs_uint8)((n + (n >> 7)) >> 8);
			}
		}
	}

	if(clr)
		dstlayer->UpdateByScript(tTVPRect(dl, dt, dl + diw, dt + dih));
	else
		dstlayer->UpdateByScript(tTVPRect(dl + dx, dt + dy, dl + dx + w, dt + dy + h));
	return TJS_S_OK;
}

class PortableClipAlphaRectCall final : public tTJSDispatch {
public:
	tjs_error TJS_INTF_METHOD FuncCall(tjs_uint32, const tjs_char *name, tjs_uint32 *,
		tTJSVariant *result, tjs_int count, tTJSVariant **args, iTJSDispatch2 *) override
	{
		if(name) return TJS_E_MEMBERNOTFOUND;
		if(result) result->Clear();
		return PortableClipAlphaRect(count, args);
	}
};

} // namespace

void RegisterPortableScripts(iTJSDispatch2 *global)
{
	if (!global) return;
	SetFunction(global, TJS_W("_portableIsNullContext"), new IsNullContext);
	SetFunction(global, TJS_W("_portableGetObjectContext"), new GetObjectContext);
	SetFunction(global, TJS_W("_portableDirlist"), new DirList);
	SetFunction(global, TJS_W("_portableIsExistentDirectory"), new IsExistentDirectory);
	SetFunction(global, TJS_W("_portableClipAlphaRect"), new PortableClipAlphaRectCall);
}
