#!/bin/sh
# Writes sbom.cdx.json: the CycloneDX 1.6 SBOM of lcd-notifications, the vcpkg
# ports it links (read from the SPDX files vcpkg installs with each port) and its
# icon (OpenMoji; keep the version below in step with resources/icon/README.md).
# Run it from the repository's root after a configure (or `vcpkg install`) has
# filled build/vcpkg_installed, whenever vcpkg.json, the version or the icon
# changes, and commit the result; the SBOM workflow checks it is current.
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
      }]),
      dependencies: [{ref: "lcd-notifications", dependsOn: (map(.name) + ["openmoji"])}]
    }
' "$@" >sbom.cdx.json
echo "sbom.cdx.json: $(jq '.components | length' sbom.cdx.json) components"
