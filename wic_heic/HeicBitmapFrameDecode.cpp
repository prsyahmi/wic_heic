#include "stdafx.h"
#include "wic_heic.h"
#include "HeifStreamReader.h"
#include "HeicBitmapDecoder.h"
#include "HeicBitmapFrameDecode.h"
#include "HeicMetadataBlockReader.h"

CHeicBitmapFrameDecode::CHeicBitmapFrameDecode(CHeicBitmapDecoder* decoder, heif::ImageHandle handle)
	: m_Count(1)
	, m_pDecoder(decoder)
	, m_Handle(handle)
	, m_Bpp(0)
	, m_PlaneInterleaved(nullptr)
	, m_Stride(0)
	, m_Decoded(false)
{
	DbgLog("%s", __FUNCTION__);

	if (m_pDecoder) {
		m_pDecoder->AddRef();
	}

	int bpc = handle.get_chroma_bits_per_pixel();
	if (bpc == -1) {
		bpc = handle.get_luma_bits_per_pixel();
	}

	m_chroma = heif_chroma_interleaved_RGB;
	m_PixelFormat = GUID_WICPixelFormat24bppRGB;
	m_Bpp = 24;

	if (bpc == 8 && !m_Handle.has_alpha_channel())
	{
		m_PixelFormat = GUID_WICPixelFormat24bppRGB;
		m_chroma = heif_chroma_interleaved_RGB;
		m_Bpp = 24;
	}
	else if (bpc == 8 && m_Handle.has_alpha_channel())
	{
		m_PixelFormat = GUID_WICPixelFormat32bppRGBA;
		m_chroma = heif_chroma_interleaved_RGBA;
		m_Bpp = 32;
	}
	else if (bpc == 10 && !m_Handle.has_alpha_channel())
	{
		m_PixelFormat = GUID_WICPixelFormat48bppRGB;
		m_chroma = heif_chroma_interleaved_RRGGBB_BE;
		m_Bpp = 32;
	}
	else if (bpc == 10 && m_Handle.has_alpha_channel())
	{
		m_PixelFormat = GUID_WICPixelFormat64bppRGBA;
		m_chroma = heif_chroma_interleaved_RRGGBBAA_BE;
		m_Bpp = 64;
	}
	else if (bpc == 12 && !m_Handle.has_alpha_channel())
	{
		m_PixelFormat = GUID_WICPixelFormat48bppRGB;
		m_chroma = heif_chroma_interleaved_RRGGBB_BE;
		m_Bpp = 48;
	}
	else if (bpc == 12 && m_Handle.has_alpha_channel())
	{
		m_PixelFormat = GUID_WICPixelFormat64bppRGBA;
		m_chroma = heif_chroma_interleaved_RRGGBBAA_BE;
		m_Bpp = 64;
	}

	// No HDR support for now
	m_chroma = heif_chroma_interleaved_RGB;
	m_PixelFormat = GUID_WICPixelFormat24bppRGB;
	m_Bpp = 24;

	DbgLog("CHeicBitmapFrameDecode: (chroma=%d, bpp=%d, bpc=%d, w=%d, h=%d)",
		m_chroma, m_Bpp, bpc, handle.get_width(), handle.get_height());
}


CHeicBitmapFrameDecode::~CHeicBitmapFrameDecode()
{
	DbgLog("%s", __FUNCTION__);

	if (m_pDecoder) {
		m_pDecoder->Release();
	}
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::QueryInterface(REFIID riid, void **ppvObject)
{
	DbgLog("%s", __FUNCTION__);

	HRESULT hr = S_OK;

	if (!ppvObject) {
		return E_POINTER;
	}

	*ppvObject = nullptr;
	if (IsEqualGUID(riid, IID_IUnknown)) {
		*ppvObject = static_cast<IUnknown*>(this);
	} else if (IsEqualGUID(riid, IID_IWICBitmapSource)) {
		*ppvObject = static_cast<IWICBitmapSource*>(this);
	} else if (IsEqualGUID(riid, IID_IWICBitmapFrameDecode)) {
		*ppvObject = static_cast<IWICBitmapFrameDecode*>(this);
	} else {
		hr = E_NOINTERFACE;
	}

	if (SUCCEEDED(hr)) {
		AddRef();
	}

	return hr;
}

ULONG STDMETHODCALLTYPE CHeicBitmapFrameDecode::AddRef(void)
{
	DbgLog("%s", __FUNCTION__);

	return ++m_Count;
}

ULONG STDMETHODCALLTYPE CHeicBitmapFrameDecode::Release(void)
{
	DbgLog("%s", __FUNCTION__);

	uint32_t n = --m_Count;
	if (m_Count == 0) {
		delete this;
	}

	return n;
}

void CHeicBitmapFrameDecode::GetStoredSize(int& width, int& height) const
{
	// DecodeImage() ignores the file's geometric transforms, so the pixel buffer is the
	// stored image. Its extent is the 'ispe' size, not the post-transform size reported by
	// get_width()/get_height() (which apply irot/imir/clap and may even swap width/height).
	int w = m_Handle.get_ispe_width();
	int h = m_Handle.get_ispe_height();
	if (w <= 0 || h <= 0) {
		// No 'ispe' box (malformed file): fall back to the handle size so we still
		// report something rather than zero.
		w = m_Handle.get_width();
		h = m_Handle.get_height();
	}
	width = w;
	height = h;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::GetSize(__RPC__out UINT *puiWidth, __RPC__out UINT *puiHeight)
{
	DbgLog("%s", __FUNCTION__);

	if (!puiWidth || !puiHeight) {
		return E_POINTER;
	}

	int w = 0;
	int h = 0;
	GetStoredSize(w, h);
	*puiWidth = static_cast<UINT>(w);
	*puiHeight = static_cast<UINT>(h);

	return S_OK;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::GetPixelFormat(__RPC__out WICPixelFormatGUID *pPixelFormat)
{
	DbgLog("%s", __FUNCTION__);

	if (!pPixelFormat) {
		return E_POINTER;
	}

	*pPixelFormat = m_PixelFormat;
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::GetResolution(__RPC__out double *pDpiX, __RPC__out double *pDpiY)
{
	DbgLog("%s", __FUNCTION__);

	if (pDpiX == nullptr || pDpiY == nullptr) {
		return E_POINTER;
	}

	*pDpiX = 96;
	*pDpiY = 96;

	return S_OK;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::CopyPalette(__RPC__in_opt IWICPalette *pIPalette)
{
	DbgLog("%s", __FUNCTION__);

	return WINCODEC_ERR_PALETTEUNAVAILABLE;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::CopyPixels(__RPC__in_opt const WICRect *prc, UINT cbStride, UINT cbBufferSize, __RPC__out_ecount_full(cbBufferSize) BYTE *pbBuffer)
{
	DbgLog("%s: (prc=%p, cbStride=%u, cbBufferSize=%u, pbBuffer=%p)", __FUNCTION__, prc, cbStride, cbBufferSize, pbBuffer);

	try
	{
		DecodeImage();
	}
	catch (...)
	{
		DbgLog("%s: Exception", __FUNCTION__);
		return WINCODEC_ERR_BADIMAGE;
	}

	if (!pbBuffer) {
		DbgLog("%s: pbBuffer is null", __FUNCTION__);
		return E_POINTER;
	}

	WICRect rc;
	rc.X = 0;
	rc.Y = 0;
	// Use the stored (ispe) dimensions to match the ignore_transformations decode;
	// go through locals because WICRect's field types vary across SDK versions.
	int storedW = 0;
	int storedH = 0;
	GetStoredSize(storedW, storedH);
	rc.Width = storedW;
	rc.Height = storedH;

	if (prc) {
		rc = *prc;
	}

	DbgLog("CopyPixels: (X=%d,Y=%d,W=%d,H=%d), outStride=%u, inStride=%d, bpp=%d",
		rc.X, rc.Y, rc.Width, rc.Height,
		cbStride, m_Stride, m_Bpp);

	int bytesPerPixel = m_Bpp / 8;
	UINT requiredSize = rc.Height * cbStride;
	if (cbBufferSize < requiredSize) {
		return E_INVALIDARG;
	}

	int offsetX = rc.X * bytesPerPixel;
	int rowBytes = rc.Width * bytesPerPixel;

	uint8_t* plane = m_PlaneInterleaved;
	plane += (m_Stride * rc.Y) + offsetX;

	uint8_t* out = pbBuffer;

	for (int height = 0; height < rc.Height; height++)
	{
		memcpy_s(out, cbBufferSize - (height * cbStride), plane, rowBytes);
		out += cbStride;
		plane += m_Stride;
	}

	return S_OK;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::GetMetadataQueryReader(__RPC__deref_out_opt IWICMetadataQueryReader **ppIMetadataQueryReader)
{
	DbgLog("%s", __FUNCTION__);

	if (!ppIMetadataQueryReader) {
		return E_POINTER;
	}

	CHeicMetadataBlockReader* pMetadataBlockReader = new(std::nothrow) CHeicMetadataBlockReader(this->m_pDecoder, this->m_Handle);
	if (!pMetadataBlockReader) {
		return E_OUTOFMEMORY;
	}

	HRESULT hr = pMetadataBlockReader->CreateQueryReader(ppIMetadataQueryReader);
	// The query reader holds its own reference to the block reader; drop ours
	// so the block reader is freed when the caller releases the query reader.
	pMetadataBlockReader->Release();
	return hr;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::GetColorContexts(UINT cCount, __RPC__inout_ecount_full_opt(cCount) IWICColorContext **ppIColorContexts, __RPC__out UINT *pcActualCount)
{
	DbgLog("%s", __FUNCTION__);

	return WINCODEC_ERR_UNSUPPORTEDOPERATION;
}

HRESULT STDMETHODCALLTYPE CHeicBitmapFrameDecode::GetThumbnail(__RPC__deref_out_opt IWICBitmapSource **ppIThumbnail)
{
	try
	{
		DbgLog("Frame::GetThumbnail@1");

		if (!ppIThumbnail) {
			return E_POINTER;
		}

		return CreateThumbnail(m_pDecoder, m_Handle, ppIThumbnail);
	}
	catch (const heif::Error& ex)
	{
		Log("GetThumbnail@Exception: %s", ex.get_message().c_str());
		return WINCODEC_ERR_CODECNOTHUMBNAIL;
	}
	catch (const std::exception& ex)
	{
		Log("GetThumbnail@Exception: %s", ex.what());
		return WINCODEC_ERR_CODECNOTHUMBNAIL;
	}
	catch (...)
	{
		Log("GetThumbnail@Exception: Unknown");
		return WINCODEC_ERR_CODECNOTHUMBNAIL;
	}

	return S_OK;
}

void CHeicBitmapFrameDecode::DecodeImage()
{
	DbgLog("%s", __FUNCTION__);

	if (m_Decoded) return;

	if (m_Handle.empty()) {
		throw std::exception("Bad image handle");
	}

	// Decode through the C API instead of heif::ImageHandle::decode_image(): the C++
	// wrapper always passes nullptr options (its DecodingOptions stub exposes no
	// fields), so ignore_transformations is only reachable here. With the flag set,
	// libheif skips the geometric transforms stored in the file (irot/imir/clap:
	// rotation, mirroring, cropping) and returns pixels in stored orientation.
	heif_decoding_options* options = heif_decoding_options_alloc();
	if (!options) {
		throw std::exception("Unable to allocate decoding options");
	}
	options->ignore_transformations = 1;

	heif_image* rawImage = nullptr;
	heif_error err = heif_decode_image(m_Handle.get_raw_image_handle(),
		&rawImage,
		heif_colorspace_RGB,
		m_chroma,
		options);
	heif_decoding_options_free(options);

	if (err.code != heif_error_Ok) {
		throw heif::Error(err);
	}

	m_Image = heif::Image(rawImage);
	m_PlaneInterleaved = m_Image.get_plane2(heif_channel_interleaved, &m_Stride);

	DbgLog("Decode: (chroma=%d, bpp=%d, stride=%d)",
		m_chroma, m_Bpp, m_Stride);

	if (!m_PlaneInterleaved || !m_Stride) {
		throw std::exception("Unable to get plane");
	}

	m_Decoded = true;
}

// Embedded thumbnails can be coded differently from the main image: Sony files,
// for example, carry a JPEG preview (no JPEG decoder is built in) and HEVC previews
// whose coded size differs from the size signalled in the file, which libheif
// rejects. Offer the first thumbnail that actually decodes; if none does, report
// "no thumbnail" so callers fall back to the main image instead of failing.
HRESULT CHeicBitmapFrameDecode::CreateThumbnail(CHeicBitmapDecoder* decoder, heif::ImageHandle& parent, IWICBitmapSource** ppIThumbnail)
{
	std::vector<heif_item_id> ids = parent.get_list_of_thumbnail_IDs();
	for (heif_item_id id : ids) {
		CHeicBitmapFrameDecode* frame = nullptr;
		try {
			heif::ImageHandle thumbHandle = parent.get_thumbnail(id);
			if (thumbHandle.empty()) {
				continue;
			}

			DbgLog("CreateThumbnail: id=%d, width=%d, height=%d", id, thumbHandle.get_width(), thumbHandle.get_height());

			frame = new(std::nothrow) CHeicBitmapFrameDecode(decoder, thumbHandle);
			if (!frame) {
				return E_OUTOFMEMORY;
			}
			frame->DecodeImage();
		}
		catch (...) {
			DbgLog("CreateThumbnail: id=%d cannot be decoded, trying the next one", id);
			if (frame) {
				frame->Release();
			}
			continue;
		}

		*ppIThumbnail = frame;
		return S_OK;
	}

	return WINCODEC_ERR_CODECNOTHUMBNAIL;
}
