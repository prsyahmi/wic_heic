#include "stdafx.h"
#include "wic_heic.h"
#include "HeifStreamReader.h"
#include "HeicBitmapDecoder.h"
#include "HeicMetadataBlockReader.h"


class CEnumUnknown : public IEnumUnknown
{
private:
	explicit CEnumUnknown(std::vector<IUnknown*> items)
		: m_refCount(1)
		, m_items(std::move(items))
		, m_index(0)
	{
	}

	virtual ~CEnumUnknown()
	{
		for (IUnknown* p : m_items)
		{
			if (p) {
				p->Release();
			}
		}
	}

	ULONG m_refCount;
	std::vector<IUnknown*> m_items;
	size_t m_index;

public:
	// Takes ownership of the references already held in items
	// (i.e. caller should NOT Release() them after passing them in).
	static HRESULT CreateInstance(std::vector<IUnknown*> items, IEnumUnknown** ppEnum)
	{
		if (!ppEnum)
			return E_INVALIDARG;

		*ppEnum = new (std::nothrow) CEnumUnknown(std::move(items));
		return *ppEnum ? S_OK : E_OUTOFMEMORY;
	}

	// --- IUnknown ---

	STDMETHODIMP QueryInterface(REFIID riid, void** ppv) override
	{
		if (!ppv)
			return E_POINTER;

		if (riid == IID_IUnknown || riid == IID_IEnumUnknown)
		{
			*ppv = static_cast<IEnumUnknown*>(this);
			AddRef();
			return S_OK;
		}

		*ppv = nullptr;
		return E_NOINTERFACE;
	}

	STDMETHODIMP_(ULONG) AddRef() override
	{
		return InterlockedIncrement(&m_refCount);
	}

	STDMETHODIMP_(ULONG) Release() override
	{
		ULONG c = InterlockedDecrement(&m_refCount);
		if (c == 0)
			delete this;
		return c;
	}

	// --- IEnumUnknown ---

	STDMETHODIMP Next(ULONG celt, IUnknown** rgelt, ULONG* pceltFetched) override
	{
		if (!rgelt)
			return E_POINTER;

		ULONG fetched = 0;
		while (fetched < celt && m_index < m_items.size())
		{
			IUnknown* pItem = m_items[m_index];
			pItem->AddRef();
			rgelt[fetched] = pItem;
			++m_index;
			++fetched;
		}

		if (pceltFetched)
			*pceltFetched = fetched;

		for (ULONG i = fetched; i < celt; ++i)
			rgelt[i] = nullptr;

		return (fetched == celt) ? S_OK : S_FALSE;
	}

	STDMETHODIMP Skip(ULONG celt) override
	{
		size_t remaining = m_items.size() - m_index;
		if (celt > remaining)
		{
			m_index = m_items.size();
			return S_FALSE;
		}
		m_index += celt;
		return S_OK;
	}

	STDMETHODIMP Reset() override
	{
		m_index = 0;
		return S_OK;
	}

	STDMETHODIMP Clone(IEnumUnknown** ppEnum) override
	{
		if (!ppEnum)
			return E_POINTER;

		// Clone shares the same underlying objects; AddRef each for the new list.
		std::vector<IUnknown*> cloned;
		cloned.reserve(m_items.size());
		for (IUnknown* p : m_items)
		{
			p->AddRef();
			cloned.push_back(p);
		}

		HRESULT hr = CreateInstance(std::move(cloned), ppEnum);
		if (SUCCEEDED(hr))
		{
			static_cast<CEnumUnknown*>(*ppEnum)->m_index = m_index;
		}
		return hr;
	}
};

CHeicMetadataBlockReader::CHeicMetadataBlockReader(CHeicBitmapDecoder* decoder, heif::ImageHandle handle)
	: m_Count(1)
	, m_Handle(handle)
	, m_pDecoder(decoder)
{
	DbgLog("%s", __FUNCTION__);

	if (m_pDecoder) {
		m_pDecoder->AddRef();
	}

	m_MetadataBlock = m_Handle.get_list_of_metadata_block_IDs();
}

CHeicMetadataBlockReader::~CHeicMetadataBlockReader()
{
	DbgLog("%s", __FUNCTION__);

	if (m_pDecoder) {
		m_pDecoder->Release();
	}
}

ULONG STDMETHODCALLTYPE CHeicMetadataBlockReader::AddRef(void)
{
	return ++m_Count;
}

ULONG STDMETHODCALLTYPE CHeicMetadataBlockReader::Release(void)
{
	uint32_t n = --m_Count;
	if (n == 0) {
		delete this;
	}

	return n;
}

HRESULT STDMETHODCALLTYPE CHeicMetadataBlockReader::QueryInterface(REFIID riid, void** ppvObject)
{
	HRESULT hr = S_OK;

	if (!ppvObject) {
		return E_POINTER;
	}

	*ppvObject = nullptr;
	if (IsEqualGUID(riid, IID_IUnknown)) {
		*ppvObject = static_cast<IUnknown*>(this);
	}
	else if (IsEqualGUID(riid, IID_IWICMetadataBlockReader)) {
		*ppvObject = static_cast<IWICMetadataBlockReader*>(this);
	}
	else {
		hr = E_NOINTERFACE;
	}

	if (SUCCEEDED(hr)) {
		AddRef();
	}

	return hr;
}

HRESULT STDMETHODCALLTYPE CHeicMetadataBlockReader::GetContainerFormat(__RPC__out GUID* pguidContainerFormat)
{
	DbgLog("%s", __FUNCTION__);

	if (!pguidContainerFormat) {
		return E_POINTER;
	}

	*pguidContainerFormat = GUID_ContainerFormatJpeg;
	//*pguidContainerFormat = GUID_ContainerFormatHEIC;
	return S_OK;
}

HRESULT STDMETHODCALLTYPE CHeicMetadataBlockReader::GetCount(__RPC__out UINT* pcCount)
{
	DbgLog("%s", __FUNCTION__);

	if (!pcCount) {
		return E_POINTER;
	}

	*pcCount = (UINT)m_MetadataBlock.size();
	DbgLog("%s -> %u", __FUNCTION__, *pcCount);

	return S_OK;
}

// HEIF stores the display rotation in its own irot/imir boxes, and libheif applies
// them when decoding, so the pixels this codec returns are already upright.
// iPhones also write the rotation into the EXIF Orientation tag, so apps that honour
// EXIF (e.g. the Windows Photos app) would rotate the picture a second time.
// The HEIF spec gives irot precedence over EXIF, so report Orientation as 1 (normal).
// tiffStart is the index of the TIFF header ("II"/"MM") in exif. Malformed data is
// left untouched.
static void NormalizeExifOrientation(std::vector<uint8_t>& exif, size_t tiffStart)
{
	if (tiffStart > exif.size() || exif.size() - tiffStart < 8) {
		return;
	}
	uint8_t* tiff = exif.data() + tiffStart;
	const size_t tiffSize = exif.size() - tiffStart;

	bool littleEndian;
	if (tiff[0] == 'I' && tiff[1] == 'I') {
		littleEndian = true;
	} else if (tiff[0] == 'M' && tiff[1] == 'M') {
		littleEndian = false;
	} else {
		return;
	}

	auto read16 = [&](size_t pos) -> uint32_t {
		return littleEndian
			? (static_cast<uint32_t>(tiff[pos]) | (static_cast<uint32_t>(tiff[pos + 1]) << 8))
			: ((static_cast<uint32_t>(tiff[pos]) << 8) | static_cast<uint32_t>(tiff[pos + 1]));
	};
	auto read32 = [&](size_t pos) -> uint32_t {
		return littleEndian
			? (read16(pos) | (read16(pos + 2) << 16))
			: ((read16(pos) << 16) | read16(pos + 2));
	};

	if (read16(2) != 42) {
		return;
	}
	const size_t ifd0 = read32(4);
	if (ifd0 > tiffSize || tiffSize - ifd0 < 2) {
		return;
	}
	const uint32_t count = read16(ifd0);
	size_t entry = ifd0 + 2;
	for (uint32_t i = 0; i < count; i++, entry += 12) {
		if (entry > tiffSize || tiffSize - entry < 12) {
			return;
		}
		// Tag 0x0112 Orientation, type 3 (SHORT), count 1: the value sits in the first 2 bytes
		if (read16(entry) == 0x0112 && read16(entry + 2) == 3 && read32(entry + 4) == 1) {
			tiff[entry + 8] = littleEndian ? 1 : 0;
			tiff[entry + 9] = littleEndian ? 0 : 1;
			return;
		}
	}
}

HRESULT STDMETHODCALLTYPE CHeicMetadataBlockReader::GetReaderByIndex(UINT nIndex, __RPC__deref_out_opt IWICMetadataReader** ppIMetadataReader)
{
	DbgLog("%s (nIndex=%u, ppIMetadataReader=%p)", __FUNCTION__, nIndex, ppIMetadataReader);

	try
	{
		if (!ppIMetadataReader) {
			return E_POINTER;
		}

		*ppIMetadataReader = nullptr;

		if (nIndex >= m_MetadataBlock.size()) {
			return E_INVALIDARG;
		}

		std::vector<uint8_t> buffer = m_Handle.get_metadata(m_MetadataBlock[nIndex]);
		std::string type = m_Handle.get_metadata_type(m_MetadataBlock[nIndex]);
		size_t payloadOffset = 0;
		GUID metadataType = GUID_MetadataFormatXMP;

		if (type == "Exif") {
			payloadOffset = 4;
			metadataType = GUID_MetadataFormatApp1;
		}
		// A malformed file can carry an Exif block shorter than its 4-byte header;
		// without this check, buffer.size() - payloadOffset wraps around.
		if (buffer.size() <= payloadOffset) {
			return WINCODEC_ERR_BADMETADATAHEADER;
		}

		if (type == "Exif") {
			// The 4-byte header is a big-endian offset from its end to the TIFF header.
			const uint32_t tiffOffset = (static_cast<uint32_t>(buffer[0]) << 24) | (static_cast<uint32_t>(buffer[1]) << 16) | (static_cast<uint32_t>(buffer[2]) << 8) | static_cast<uint32_t>(buffer[3]);
			if (tiffOffset < buffer.size() - payloadOffset) {
				NormalizeExifOrientation(buffer, payloadOffset + tiffOffset);
			}
		}

		IStream* pStream = SHCreateMemStream(buffer.data() + payloadOffset, static_cast<UINT>(buffer.size() - payloadOffset));
		if (!pStream) {
			return E_OUTOFMEMORY;
		}

		HRESULT hr = S_OK;
		IWICComponentFactory* pFactory = nullptr;

		hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pFactory));

		if (!SUCCEEDED(hr)) {
			pStream->Release();
			return hr;
		}

		hr = pFactory->CreateMetadataReader(
			metadataType,
			nullptr,
			WICPersistOptionDefault,
			pStream,
			ppIMetadataReader
		);

		DbgLog("%s -> hr=0x%08X, *ppIMetadataReader=%p, totalBlock=%d, payloadSize=%d, payloadOffset=%d", __FUNCTION__,
			hr, *ppIMetadataReader, (int)m_MetadataBlock.size(), (int)buffer.size(), (int)payloadOffset);

		pFactory->Release();
		pStream->Release();

		return hr;
	}
	catch (const heif::Error& ex)
	{
		Log("%s: heif exception %d, %d, %s", __FUNCTION__, ex.get_code(), ex.get_subcode(), ex.get_message().c_str());
		return WINCODEC_ERR_BADMETADATAHEADER;
	}
	catch (const std::exception& ex)
	{
		Log("%s: exception %s", __FUNCTION__, ex.what());
		return WINCODEC_ERR_BADMETADATAHEADER;
	}
	catch (...)
	{
		Log("%s: unknown exception", __FUNCTION__);
		return WINCODEC_ERR_BADMETADATAHEADER;
	}
}

HRESULT STDMETHODCALLTYPE CHeicMetadataBlockReader::GetEnumerator(__RPC__deref_out_opt IEnumUnknown** ppIEnumMetadata)
{
	// This section is made by claude
	DbgLog("%s (ppIMetadataReader=%p)", __FUNCTION__, ppIEnumMetadata);

	if (!ppIEnumMetadata) {
		return E_POINTER;
	}

	*ppIEnumMetadata = nullptr;

	UINT cCount = 0;
	HRESULT hr = GetCount(&cCount);
	if (FAILED(hr)) {
		return hr;
	}

	std::vector<IUnknown*> items;
	items.reserve(cCount);

	for (UINT i = 0; i < cCount; ++i)
	{
		IWICMetadataReader* pReader = nullptr;
		hr = GetReaderByIndex(i, &pReader);
		if (FAILED(hr))
		{
			// Release anything already collected before bailing out.
			for (IUnknown* p : items) {
				p->Release();
			}
			return hr;
		}

		// pReader already holds the one reference GetReaderByIndex returned;
		// CEnumUnknown takes ownership of it, so no extra AddRef here.
		items.push_back(pReader);
	}

	return CEnumUnknown::CreateInstance(std::move(items), ppIEnumMetadata);
}

HRESULT STDMETHODCALLTYPE CHeicMetadataBlockReader::CreateQueryReader(IWICMetadataQueryReader** ppIQueryReader)
{
	HRESULT hr = S_OK;
	IWICComponentFactory* pFactory = nullptr;

	if (!ppIQueryReader) {
		return E_POINTER;
	}

	hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pFactory));

	if (!SUCCEEDED(hr)) {
		return hr;
	}

	// Create the individual Exif block reader
	hr = pFactory->CreateQueryReaderFromBlockReader(
		this,
		ppIQueryReader
	);

	pFactory->Release();

	return hr;
}

