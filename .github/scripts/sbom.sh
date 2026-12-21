#!/bin/sh
# Writes sbom.cdx.json: the CycloneDX 1.6 SBOM of lcd-notifications, the vcpkg
# ports it links (read from the SPDX files vcpkg installs with each port), its
# icon (OpenMoji; keep the version below in step with resources/icon/README.md)
# and the fonts noto-cjk.bin is drawn from (keep their versions in step with
# resources/fonts/README.md). Run it from the repository's root after a
# configure (or `vcpkg install`) has filled build/vcpkg_installed, whenever
# vcpkg.json, the version, the icon or the fonts change, and commit the result;
# the SBOM workflow checks it is current.
#
#   .github/scripts/sbom.sh [vcpkg-installed-dir]
#
# Needs jq. The output is reproducible and the same on every platform: vcpkg's
# build helpers (vcpkg-*), timestamps, serial numbers and the triplet are left
# out.
set -eu

installed=${1:-build/vcpkg_installed}
version=$(sed -n 's/^project(LcdNotifications VERSION \([0-9.]*\) .*/\1/p' CMakeLists.txt)
if [ -z "$version" ]; then
  echo "no version in CMakeLists.txt's project()" >&2
  exit 1
fi
set -- "$installed"/*/share/*/vcpkg.spdx.json
if [ ! -f "$1" ]; then
  echo "no vcpkg.spdx.json under $installed: configure or run vcpkg install first" >&2
  exit 1
fi

jq -n --arg version "$version" '
  [inputs | .packages[] | select(.SPDXID == "SPDXRef-port")
    | select(.name | startswith("vcpkg-") | not)]
  | unique_by(.name)
  | {
      bomFormat: "CycloneDX",
      specVersion: "1.6",
      version: 1,
      metadata: {
        component: {
          type: "application",
          "bom-ref": "lcd-notifications",
          name: "lcd-notifications",
          version: $version,
          licenses: [{license: {id: "Apache-2.0"}}]
        }
      },
      components: (map({
        type: "library",
        "bom-ref": .name,
        name: .name,
        version: .versionInfo,
        licenses: [{expression: .licenseConcluded}],
        purl: ([.externalRefs[] | select(.referenceType == "purl")
                | .referenceLocator | sub("\\?.*$"; "")] | first),
        externalReferences: [{type: "website", url: .homepage}
                             | select(.url != null)]
      }) + [{
        type: "data",
        "bom-ref": "openmoji",
        name: "openmoji",
        version: "17.0.0",
        description: "The app icon: the pager emoji (U+1F4DF), cropped (resources/icon/)",
        licenses: [{license: {id: "CC-BY-SA-4.0"}}],
        externalReferences: [{type: "website", url: "https://openmoji.org/"}]
      }, {
        type: "data",
        "bom-ref": "noto-sans-cjk",
        name: "noto-sans-cjk",
        version: "2.004",
        description: "Noto Sans CJK HK, TC, SC and JP Medium: 16 px bitmaps drawn from them, not the fonts, in resources/fonts/noto-cjk.bin",
        copyright: "© 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name \"Source\"",
        licenses: [{license: {id: "OFL-1.1"}}],
        externalReferences: [{type: "website", url: "https://github.com/notofonts/noto-cjk"}]
      }, {
        type: "data",
        "bom-ref": "noto-sans-mono-cjk",
        name: "noto-sans-mono-cjk",
        version: "2.004",
        description: "Noto Sans Mono CJK HK, TC, SC and JP Bold: 32 px bitmaps drawn from them, not the fonts, in resources/fonts/noto-cjk.bin",
        copyright: "© 2014-2021 Adobe (http://www.adobe.com/), with Reserved Font Name \"Source\"",
        licenses: [{license: {id: "OFL-1.1"}}],
        externalReferences: [{type: "website", url: "https://github.com/notofonts/noto-cjk"}]
      }, {
        type: "data",
        "bom-ref": "noto-sans-mono",
        name: "noto-sans-mono",
        version: "2.015",
        description: "Noto Sans Mono Bold: Latin, Greek and Cyrillic bitmaps drawn from it, not the font, in resources/fonts/noto-cjk.bin",
        copyright: "Copyright 2022 The Noto Project Authors (https://github.com/notofonts/latin-greek-cyrillic)",
        licenses: [{license: {id: "OFL-1.1"}}],
        externalReferences: [{type: "website", url: "https://github.com/notofonts/notofonts.github.io"}]
      }]),
      dependencies: [{ref: "lcd-notifications", dependsOn: (map(.name) + ["openmoji", "noto-sans-cjk", "noto-sans-mono-cjk", "noto-sans-mono"])}]
    }
' "$@" >sbom.cdx.json
echo "sbom.cdx.json: $(jq '.components | length' sbom.cdx.json) components"
