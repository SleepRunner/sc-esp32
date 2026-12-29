#!/bin/sh
# Rebuilds firmware/components/core/generated from the .proto files. Needs tools/.venv.
set -e
cd "$(dirname "$0")/../firmware/components/core"
mkdir -p generated
../../../tools/.venv/bin/nanopb_generator -q -I proto -D generated sc/game/telemetry/v1/api.proto sc/game/telemetry/v1/types.proto
find generated -name '*.pb.c' -delete # only field numbers and enums are used
