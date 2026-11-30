# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Nadhr's Linux build image: ungoogled-chromium-portablelinux's image
# (docker/build.Dockerfile, built first as chromium-builder:trixie-slim) plus
# what Nadhr's steps need (7-Zip for the uBlock Origin archive).
FROM chromium-builder:trixie-slim
USER root
RUN apt-get -y update && apt-get -y install p7zip-full && rm -rf /var/lib/apt/lists/*
USER builder
