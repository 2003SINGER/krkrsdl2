// Optional WebP support for the portable KAG build.
//
// KiriKiri Z games in the wild sometimes store WebP data under .png names.
// The bundled PNG loader rejects such data ("Not a PNG file"). On macOS the
// system ImageIO framework can decode WebP (and many other formats) without
// adding another codec library. We register an override for the .png handler
// which sniffs the stream and delegates to ImageIO only when it is WebP;
// ordinary PNGs continue through the original loader unchanged.
//
// This file is part of the parent repository; no changes to the external/krkrz
// submodule are required.
#include "tjsCommHead.h"

#include "GraphicsLoaderIntf.h"
#include "StorageIntf.h"
#include "MsgIntf.h"
#include "DebugIntf.h"
#include "tjsDictionary.h"

#include <vector>
#include <cstring>

#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#endif

namespace {

bool IsWebPStream(tTJSBinaryStream *src)
{
	if (!src) return false;
	const tjs_uint64 pos = src->GetPosition();
	unsigned char header[12];
	const tjs_uint got = src->Read(header, sizeof(header));
	src->SetPosition(pos);
	return got == sizeof(header) && memcmp(header, "RIFF", 4) == 0 &&
		memcmp(header + 8, "WEBP", 4) == 0;
}

} // namespace

#if defined(__APPLE__)
namespace {
bool ReadWholeStream(tTJSBinaryStream *src, std::vector<unsigned char> &out)
{
	if (!src) return false;
	const tjs_uint64 size = src->GetSize();
	if (size == 0 || size > (tjs_uint64)512 * 1024 * 1024) return false;
	out.resize((size_t)size);
	src->SetPosition(0);
	return src->Read(out.data(), (tjs_uint)size) == (tjs_uint)size;
}

struct DecodedImage {
	tjs_uint width = 0;
	tjs_uint height = 0;
	std::vector<unsigned char> pixels; // RGBA, straight alpha
};

bool DecodeWithImageIO(const std::vector<unsigned char> &data, DecodedImage &out)
{
	CFDataRef cfdata = CFDataCreate(kCFAllocatorDefault, data.data(), (CFIndex)data.size());
	if (!cfdata) return false;
	CGImageSourceRef source = CGImageSourceCreateWithData(cfdata, nullptr);
	CFRelease(cfdata);
	if (!source) return false;
	CGImageRef image = CGImageSourceCreateImageAtIndex(source, 0, nullptr);
	CFRelease(source);
	if (!image) return false;
	out.width = (tjs_uint)CGImageGetWidth(image);
	out.height = (tjs_uint)CGImageGetHeight(image);
	if (out.width == 0 || out.height == 0 || out.width >= 65536 || out.height >= 65536)
	{
		CGImageRelease(image);
		return false;
	}
	CGColorSpaceRef colorspace = CGColorSpaceCreateDeviceRGB();
	CGContextRef context = CGBitmapContextCreate(
		nullptr, out.width, out.height, 8, (size_t)out.width * 4, colorspace,
		kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
	CGColorSpaceRelease(colorspace);
	if (!context)
	{
		CGImageRelease(image);
		return false;
	}
	CGContextSetBlendMode(context, kCGBlendModeCopy);
	CGContextDrawImage(context, CGRectMake(0, 0, out.width, out.height), image);
	CGImageRelease(image);
	out.pixels.resize((size_t)out.width * out.height * 4);
	memcpy(out.pixels.data(), CGBitmapContextGetData(context), out.pixels.size());
	CGContextRelease(context);
	// The PNG loader yields straight alpha; undo ImageIO's premultiplication.
	for (size_t i = 0; i + 3 < out.pixels.size(); i += 4)
	{
		const unsigned int a = out.pixels[i + 3];
		if (a != 0 && a != 255)
		{
			out.pixels[i + 0] = (unsigned char)((out.pixels[i + 0] * 255 + a / 2) / a);
			out.pixels[i + 1] = (unsigned char)((out.pixels[i + 1] * 255 + a / 2) / a);
			out.pixels[i + 2] = (unsigned char)((out.pixels[i + 2] * 255 + a / 2) / a);
		}
	}
	return true;
}

void LoadWebP(void *callbackdata, tTVPGraphicSizeCallback sizecallback,
	tTVPGraphicScanLineCallback scanlinecallback, tTJSBinaryStream *src,
	tTVPGraphicLoadMode mode)
{
	std::vector<unsigned char> data;
	DecodedImage image;
	if (!ReadWholeStream(src, data) || !DecodeWithImageIO(data, image))
		TVPThrowExceptionMessage(TVPPNGLoadError, TJS_W("WebP decode error"));
	sizecallback(callbackdata, image.width, image.height);
	const bool swap = (mode != glmNormalRGBA);
	for (tjs_uint y = 0; y < image.height; y++)
	{
		unsigned char *scanline = (unsigned char*)scanlinecallback(callbackdata, (tjs_int)y);
		if (!scanline) break;
		const unsigned char *srcrow = &image.pixels[(size_t)y * image.width * 4];
		if (swap)
		{
			for (tjs_uint x = 0; x < image.width; x++)
			{
				scanline[x * 4 + 0] = srcrow[x * 4 + 2];
				scanline[x * 4 + 1] = srcrow[x * 4 + 1];
				scanline[x * 4 + 2] = srcrow[x * 4 + 0];
				scanline[x * 4 + 3] = srcrow[x * 4 + 3];
			}
		}
		else
		{
			memcpy(scanline, srcrow, (size_t)image.width * 4);
		}
		scanlinecallback(callbackdata, -1);
	}
}

bool HeaderWebP(tTJSBinaryStream *src, iTJSDispatch2 **dic)
{
	std::vector<unsigned char> data;
	if (!ReadWholeStream(src, data)) return false;
	CFDataRef cfdata = CFDataCreate(kCFAllocatorDefault, data.data(), (CFIndex)data.size());
	if (!cfdata) return false;
	CGImageSourceRef source = CGImageSourceCreateWithData(cfdata, nullptr);
	CFRelease(cfdata);
	if (!source) return false;
	CFDictionaryRef props = CGImageSourceCopyPropertiesAtIndex(source, 0, nullptr);
	CFRelease(source);
	if (!props) return false;
	int width = 0, height = 0;
	CFNumberRef nw = (CFNumberRef)CFDictionaryGetValue(props, kCGImagePropertyPixelWidth);
	CFNumberRef nh = (CFNumberRef)CFDictionaryGetValue(props, kCGImagePropertyPixelHeight);
	if (nw) CFNumberGetValue(nw, kCFNumberIntType, &width);
	if (nh) CFNumberGetValue(nh, kCFNumberIntType, &height);
	CFRelease(props);
	if (width <= 0 || height <= 0) return false;
	*dic = TJSCreateDictionaryObject();
	tTJSVariant val((tjs_int64)width);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("width"), 0, &val, (*dic));
	val = tTJSVariant((tjs_int64)height);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("height"), 0, &val, (*dic));
	val = tTJSVariant((tjs_int64)32);
	(*dic)->PropSet(TJS_MEMBERENSURE, TJS_W("bpp"), 0, &val, (*dic));
	return true;
}
} // namespace
#endif

static void PortablePNGLoadHandler(void *formatdata, void *callbackdata,
	tTVPGraphicSizeCallback sizecallback, tTVPGraphicScanLineCallback scanlinecallback,
	tTVPMetaInfoPushCallback metainfopushcallback, tTJSBinaryStream *src,
	tjs_int32 keyidx, tTVPGraphicLoadMode mode)
{
#ifdef __APPLE__
	if (IsWebPStream(src))
	{
		LoadWebP(callbackdata, sizecallback, scanlinecallback, src, mode);
		return;
	}
#endif
	TVPLoadPNG(formatdata, callbackdata, sizecallback, scanlinecallback,
		metainfopushcallback, src, keyidx, mode);
}

static void PortablePNGHeaderHandler(void *formatdata, tTJSBinaryStream *src, iTJSDispatch2 **dic)
{
#ifdef __APPLE__
	if (IsWebPStream(src))
	{
		if (HeaderWebP(src, dic)) return;
	}
#endif
	TVPLoadHeaderPNG(formatdata, src, dic);
}

// Called from Application.cpp during startup, before any game script runs.
void TVPRegisterPortableImageHandlers()
{
	static bool registered = false;
	if (registered) return;
	registered = true;
	TVPRegisterGraphicLoadingHandler(ttstr(TJS_W(".png")),
		PortablePNGLoadHandler, PortablePNGHeaderHandler,
		TVPSaveAsPNG, TVPAcceptSaveAsPNG, nullptr);
}
