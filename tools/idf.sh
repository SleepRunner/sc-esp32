#!/bin/sh
# Runs idf.py for firmware/ inside Espressif's container, for example: tools/idf.sh build
cd "$(dirname "$0")/../firmware"
exec docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD:/project" -w /project --tmpfs /opt/esp/root_managed_components:mode=1777 ${IDF_DOCKER_ARGS} \
    espressif/idf:release-v5.5 idf.py "$@"
