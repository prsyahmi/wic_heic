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
