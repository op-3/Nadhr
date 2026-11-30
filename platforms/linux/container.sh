#!/bin/bash
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs platforms/linux/build.sh in the Nadhr build container.
#   container.sh image            build the image (upstream base + Nadhr layer)
#   container.sh prepare|compile|package
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
IMAGE="nadhr-linux-builder"

if [ "${1:-}" = image ]; then
	docker build -t chromium-builder:trixie-slim \
		-f "${ROOT}/upstream/ungoogled-chromium-portablelinux/docker/build.Dockerfile" \
		"${ROOT}/upstream/ungoogled-chromium-portablelinux/docker"
	docker build -t "${IMAGE}" -f "${ROOT}/platforms/linux/Dockerfile" "${ROOT}/platforms/linux"
	exit 0
fi

docker run --rm -i -u "$(id -u):$(id -g)" -v "${ROOT}:/repo" -w /repo \
	-e NADHR_NINJA_TIMEOUT "${IMAGE}" bash /repo/platforms/linux/build.sh "$@"
