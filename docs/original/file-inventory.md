# Original Game File Inventory

## Reference dataset

The local reference dataset contains seven files.

The exact game revision remains unidentified. File sizes and hashes
identify this dataset independently of any claimed version number.

| File | Size (bytes) | Identification |
|---|---:|---|
| WOE.EXE | 86624 | MS-DOS executable |
| WOE.LIB | 5570560 | Binary data file |
| WOE.RSC | 17386700 | Indexed resource container |
| WOE.CFG | 1680 | ASCII configuration with CRLF |
| SETUP.COM | 11694 | DOS COM executable |
| HELP.EXE | 389136 | DOS self-extracting PKZIP archive |
| WoE.ico | 766 | Icon file |

WOE.CFG may contain user-specific settings and is not necessarily
identical across installations.

## Reference SHA-256 hashes

The following hashes identify the local reference files.

```text
bf7993043dc648024656950845a52249875bd91f72def9b8eb3fbc4c4171b3d8  WOE.EXE
92808a4125b2324c8bfd220b6946e8d9c1b80d1268aae7fb8238c928c0d2baf2  WOE.LIB
3bbf4ebd7abfe4b58e253a05ebee29ea3fcad8f8f9cf0c3291f24e53c6fdc876  WOE.RSC
759cbe105c3688da1adde94141c515b566908b7f3a219b947d45f92e7deb8d4e  WOE.CFG
cd1cd9576cde033984920fa61d0a4283bef138adb9eb5fbd1ecc6bff04584a3e  SETUP.COM
e326f6f25dd676f0a8fafa3ef564e64ace9bed434106d549384d6cecdc1180f6  HELP.EXE
02a360ece5f928ab5eba50594bd8eeda8f6398ee59aac640ad87a32f8a04fa2a  WoE.ico
```

## Verification

From the repository root:

    cd original
    shasum -a 256 *
    file *

Compare the results with the documented reference dataset.

## Configuration observations

WOE.CFG contains readable ASCII configuration entries.

The inspected keyboard entries appear to use fixed-width 48-byte
records and conventional PC keyboard scan codes.

This interpretation must be validated against the complete file
and the original configuration loader.

In the [RE-003 startup capture](woe-rsc.md#re-003--dos-startup-trace), lines
5203–5204 show a mode-2 open request for WOE.CFG. Lines 5206–8566
contain 1,681 one-byte read requests, followed by close at 8568. The size
of 1,680 bytes makes a final EOF probe plausible. Returned lengths and the
identity of the calling routine remain unresolved.

Original files must remain unchanged.
