## v1.2.3 - 2026-12-31
- dec: Report EXIF Orientation as 1 since HEIF transforms are already applied
- installer: Add icon and update vendor

## v1.2.0 - 2026-12-29
- deps: kvazaar: https://github.com/ultravideo/kvazaar/commit/e5f407fb94639e54ad9be62013d692dd0445fbbf
- deps: libde265: https://github.com/strukturag/libde265/commit/4fb298ec1af0686211dc2def73f4f41c2ce19ce5
- deps: libheif: https://github.com/strukturag/libheif/commit/12a259a5882dd99d45ec5fc77e296a3b620d1e2e
- installer: Register .hif (Canon HEIF) for thumbnails
- thumbnail: Return and decode first thumbnail that success

## v1.1.20 - 2026-12-11
- Fix metadata reader leaks and an out-of-bounds read on short Exif blocks
- Stop registering the decoder for AVIF files

## v1.1.16 - 2026-07-26
- Add ARM64 build
- deps: kvazaar: https://github.com/ultravideo/kvazaar/commit/d6815293f34a094e26ba6c50b8644660ddc13e09
- deps: libde265: https://github.com/strukturag/libde265/commit/4d45a6b36767318237771e1b3faf41773c4af4ad
- deps: libheif: https://github.com/strukturag/libheif/commit/1a3583bcce77de6d3f8701c0758e3954863681ba

## v1.1.11 - 2026-07-26
- Implement metadata reader

## v1.1.8 - 2026-07-21
- Fix issue reported by static code analysis 
- log: Fix DbgLog leaves behind argument list on release build 

## v1.1.5 - 2026-07-21
- Fix MSI version

## v1.1.4 - 2026-07-20
- Fix decoding bpp
- Fix encoding WritePixels back to source buffer

## v1.0.8 - 2026-04-19
- Fix palette and thumbnail return value
- Implement GetDecoderInfo / GetIncoderInfo
- Decode image during CopyPixels
- Remove GetPreview implementation
- installer: Add UI

## v1.0.7 - 2025-08-14
- Fix opening on wine due to non-zero initial seek offset

## v1.0.6 - 2025-08-14
- Register .heic, .heif as file image type for explorer and thumbnail cache
- Fix memory leaks

## v1.0.5 - 2025-08-13
- Add installer

## v1.0.4 - 2025-08-13
- Replace x265 encoder with libkvazaar
- Update libde265 to 1.0.16, libheif to 1.21.0
- Decode in 8-bit only, >8 bit will be converted
- Add more heif file format

## v1.0.3 - 2022-09-26
- x86: Fix missing exports for registering/unregistering dll

## v1.0.2 - 2022-09-21
- Fix crash when reading thumbnails from heic file without thumbnails

## v1.0.1 - 2022-09-21
- Switch to static build
- Add encoding support (8 bit only)
- Add thumbnail/preview support

## v1.0.0 - 2022-09-19
- Initial Release
