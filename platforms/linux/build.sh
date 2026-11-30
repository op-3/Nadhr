#!/bin/bash
# Copyright 2026 The Nadhr Authors
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Nadhr Linux build. Reuses ungoogled-chromium-portablelinux's steps (its
# scripts/shared.sh: toolchain, sysroot, crubit, GN) and adds Nadhr's layers.
# Runs inside the build container (platforms/linux/container.sh), repo at /repo.
#
#   build.sh prepare   fetch sources, apply all patch layers, configure
#   build.sh compile   ninja within a time budget; writes build/.status
#                      ("running" to resume in the next CI stage, or "completed")
#   build.sh package   build/dist/nadhr_<version>_linux_x64.tar.xz
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
PL="${ROOT}/upstream/ungoogled-chromium-portablelinux"

# shellcheck source=/dev/null
. "${PL}/scripts/shared.sh"

# shared.sh's variables, pointed at Nadhr's build directory (not the submodule).
setup_arch
_root="${PL}"                      # flags.linux.gn and the Linux patch layer
_main_repo="${PL}/ungoogled-chromium"
_build_dir="${ROOT}/build"
_dl_cache="${_build_dir}/download_cache"
_src_dir="${_build_dir}/src"
_out_dir="${_src_dir}/out/Default"
export RUSTUP_HOME="${_src_dir}/rustup"
export CARGO_HOME="${_src_dir}/rustup"
export PATH="${CARGO_HOME}/bin:${PATH}"
mkdir -p "${_dl_cache}" "${RUSTUP_HOME}"

nadhr_prepare() {
	fetch_sources false false

	# Nadhr's own downloads (uBlock Origin, SHA-256 checked) and their preparation.
	python3 "${_main_repo}/utils/downloads.py" retrieve -i "${ROOT}/downloads.ini" -c "${_dl_cache}"
	python3 "${_main_repo}/utils/downloads.py" unpack -i "${ROOT}/downloads.ini" -c "${_dl_cache}" "${_src_dir}"
	python3 "${ROOT}/utils/prepare_ublock.py" "${_src_dir}/third_party/ublock"

	if [ ! -f "${_src_dir}/.patched.stamp" ]; then
		python3 "${_main_repo}/utils/prune_binaries.py" "${_src_dir}" "${_main_repo}/pruning.list"
		# ungoogled-chromium, then the Linux layer, then Nadhr: as on Windows.
		python3 "${_main_repo}/utils/patches.py" apply "${_src_dir}" \
			"${_main_repo}/patches" "${PL}/patches" "${ROOT}/patches"
		cp -r "${ROOT}/overlay/." "${_src_dir}/"
		python3 "${ROOT}/utils/name_substitution.py" "${_src_dir}"
		touch "${_src_dir}/.patched.stamp"
	fi
	apply_domsub

	# Threat lists shipped with the browser (next to the executable).
	(cd "${ROOT}" && python3 -m threat_intel.build bundle \
		--out "${_out_dir}/nadhr_threat_lists" \
		--psl "${_src_dir}/net/base/registry_controlled_domains/effective_tld_names.dat")

	install_rustup
	write_gn_args
	fix_tool_downloading
	setup_toolchain
	gn_gen
}

nadhr_compile() {
	export RUSTC_BOOTSTRAP=1
	# shellcheck disable=SC2016  # $ORIGIN is for the linker, not the shell.
	export RUSTFLAGS+=' -Clink-args=-Wl,-z,origin -Clink-args=-Wl,-rpath,$ORIGIN/../lib'
	cd "${_src_dir}"
	set +e
	timeout -k 5m -s INT "${NADHR_NINJA_TIMEOUT:-17400}s" ninja -C out/Default chrome chromedriver
	local rc=$?
	set -e
	if [ "${rc}" -eq 124 ]; then
		echo running > "${_build_dir}/.status"
		echo "Time budget reached; the next stage resumes."
		return 0
	fi
	if [ "${rc}" -eq 0 ] && [ -x "${_out_dir}/chrome" ]; then
		echo completed > "${_build_dir}/.status"
	fi
	return "${rc}"
}

nadhr_package() {
	local version
	version="$(cat "${_main_repo}/chromium_version.txt")-$(cat "${_main_repo}/revision.txt")"
	local name="nadhr_${version}_linux_x64"
	local stage="${_build_dir}/dist/${name}"
	rm -rf "${stage}" && mkdir -p "${stage}"
	local files="chrome chrome_100_percent.pak chrome_200_percent.pak chrome_crashpad_handler
		chromedriver chrome-wrapper icudtl.dat libEGL.so libGLESv2.so libqt5_shim.so
		libqt6_shim.so libvk_swiftshader.so libvulkan.so.1 locales nadhr_threat_lists
		product_logo_48.png resources.pak v8_context_snapshot.bin vk_swiftshader_icd.json
		xdg-mime xdg-settings"
	for file in ${files}; do
		if [ -e "${_out_dir}/${file}" ]; then
			cp -r "${_out_dir}/${file}" "${stage}/"
		elif [ "${file}" = nadhr_threat_lists ] || [ "${file}" = chrome ]; then
			echo "missing required file: ${file}" >&2
			return 1
		fi
	done
	install -m 755 "${ROOT}/platforms/linux/nadhr" "${stage}/nadhr"
	install -m 644 "${ROOT}/platforms/linux/nadhr.desktop" "${stage}/nadhr.desktop"
	(cd "${_build_dir}/dist" && tar -cf - "${name}" | xz -T0 -6 > "${name}.tar.xz")
	rm -rf "${stage}"
	echo "Package: ${_build_dir}/dist/${name}.tar.xz"
}

case "${1:-}" in
	prepare) nadhr_prepare ;;
	compile) nadhr_compile ;;
	package) nadhr_package ;;
	*) echo "usage: $0 prepare|compile|package" >&2; exit 2 ;;
esac
