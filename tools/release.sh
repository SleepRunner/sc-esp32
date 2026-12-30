#!/bin/sh
# Builds the ready-to-flash image for people without a toolchain and puts it in release/.
set -e
cd "$(dirname "$0")/.."
tools/idf.sh build
tools/idf.sh merge-bin -o companion.bin
mkdir -p release
cp firmware/build/companion.bin release/sc-companion.bin
(cd release && sha256sum sc-companion.bin > sc-companion.bin.sha256)

m=firmware/managed_components
{
    echo "Licences of the software and data inside sc-companion.bin"
    for f in firmware/components/core/proto/LicenseRef-StarCitizen-Developer-Terms.txt \
        firmware/components/ui/fonts/OFL.txt firmware/components/nanopb/LICENSE.txt \
        $m/lvgl__lvgl/LICENCE.txt $m/lvgl__lvgl/src/libs/qrcode/LICENSE.txt \
        $m/lvgl__lvgl/src/stdlib/builtin/LICENSE_SPRINTF.txt \
        $m/lvgl__lvgl/scripts/built_in_font/font_license/Montserrat/OFL.txt \
        $m/espressif__nghttp/nghttp2/LICENSE; do
        printf '\n\n===== %s =====\n\n' "${f#firmware/}"
        cat "$f"
    done
    docker run --rm --entrypoint sh espressif/idf:release-v5.5 -ec '
        cd /opt/esp/idf
        gcc=$(echo /opt/esp/tools/xtensa-esp-elf/*/xtensa-esp-elf/share/licenses/gcc/gcc)
        for f in LICENSE docs/en/COPYRIGHT.rst components/freertos/FreeRTOS-Kernel/LICENSE.md components/lwip/lwip/COPYING \
            components/mbedtls/mbedtls/LICENSE components/wpa_supplicant/COPYING components/http_parser/LICENSE.txt \
            components/newlib/COPYING.NEWLIB components/esp_wifi/lib/LICENSE components/esp_phy/lib/LICENSE \
            components/esp_coex/lib/LICENSE "$gcc/COPYING3" "$gcc/../COPYING.RUNTIME"; do
            [ -f "$f" ] || { echo "missing $f" >&2; exit 1; }
            printf "\n\n===== ESP-IDF: %s =====\n\n" "${f##*/share/licenses/}"
            cat "$f"
        done'
} > release/THIRD-PARTY-LICENSES.txt
ls -l release
