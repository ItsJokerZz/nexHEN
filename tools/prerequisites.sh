#!/bin/bash
# Copyright (C) 2026 ItsJokerZz
#
# This program is free software; you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the
# Free Software Foundation; either version 3, or (at your option) any
# later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program; see the file COPYING. If not, see
# <http://www.gnu.org/licenses/>.

set -o pipefail

export GIT_TERMINAL_PROMPT=0

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

source "$ROOT/tools/log_handler.sh"

case "${1,,}" in
    ps4) PLATFORMS=(PS4) ;;
    ps5) PLATFORMS=(PS5) ;;
    deps) PLATFORMS=() ;;
    ""|all) PLATFORMS=(PS4 PS5) ;;
    *) log_error "Unknown system '$1', expected ps4, ps5, deps or all"; exit 1 ;;
esac

case "${2,,}" in
    "") FORCE=0 ;;
    force) FORCE=1 ;;
    *) log_error "Unknown option '$2', expected force"; exit 1 ;;
esac

for platform in "${PLATFORMS[@]}"; do
    sdk_var="${platform}_PAYLOAD_SDK"
    if [ -z "${!sdk_var}" ] || [ ! -d "${!sdk_var}" ]; then
        log_error "$sdk_var is not set to a directory; export it in your environment"
        exit 1
    fi
    export "$sdk_var"
done

log_progress() { log_step INFO "" "$1" "$CYAN"; }

DEPS="$ROOT/assets/deps"
DEPS_HOST="${DEPS_HOST:-https://github.com}"
JSON_RELEASES="https://github.com/nlohmann/json/releases"
BINLDR_REPO="${BINLDR_REPO:-ps-payload-dev/binldr}"
FTPSRV_REPO="${FTPSRV_REPO:-ps-payload-dev/ftpsrv-nxg}"
KLOGSRV_REPO="${KLOGSRV_REPO:-ps-payload-dev/klogsrv-nxg}"
GDBSRV_REPO="${GDBSRV_REPO:-ps-payload-dev/gdbsrv-nxg}"
WEBSRV_REPO="${WEBSRV_REPO:-ps-payload-dev/websrv-nxg}"
SHSRV_REPO="${SHSRV_REPO:-ps-payload-dev/shsrv-nxg}"
RPCSRV_REPO="${RPCSRV_REPO:-ps-payload-dev/rpcsrv}"
RNPS_DUMPER_REPO="${RNPS_DUMPER_REPO:-ps-payload-dev/rnps-dumper}"
KSTUFF_NG_REPO="EchoStretch/kstuff-ng"

HOST_STATE=""
REMOTE_HEAD=""

deps_host_up() {
    local rest host port

    if [ -z "$HOST_STATE" ]; then
        rest="${DEPS_HOST#*://}"
        rest="${rest%%/*}"
        host="${rest%%:*}"
        port="${rest##*:}"

        if [ "$port" = "$rest" ]; then
            [[ "$DEPS_HOST" == https://* ]] && port=443 || port=80
        fi

        timeout 3 bash -c "exec 3<>/dev/tcp/$host/$port" 2> /dev/null
        HOST_STATE=$?

        (( HOST_STATE == 0 )) || log_warn "Could not reach $DEPS_HOST; keeping what is already here"
    fi

    return "$HOST_STATE"
}

remote_head() {
    REMOTE_HEAD=""

    if [[ "$1" == "$DEPS_HOST"/* ]] && ! deps_host_up; then
        return 1
    fi

    REMOTE_HEAD="$(timeout 20 git ls-remote "$1" HEAD 2> /dev/null | cut -f1)"
    [ -n "$REMOTE_HEAD" ]
}

keep_existing() {
    local asset="$1" reason="$2"

    if (( ! FORCE )) && [ -s "$asset" ]; then
        log_warn "$reason; keeping the existing $asset"
        return 0
    fi

    log_error "$reason"
    return 1
}

stamp_path() {
    printf '%s/%s.rev' "$STAMP_DIR" "$(basename "$1")"
}

deps_state() {
    local dir state=""

    for dir in "${PTRACE_DIR:-$DEPS/lib-ptrace}" "${ELFLDR_DIR:-$DEPS/elfldr}" "${NINES_DIR:-$DEPS/NineS}"; do
        state+="$(git -C "$dir" rev-parse --short HEAD 2> /dev/null) "
    done

    printf '%s' "$state"
}

asset_current() {
    local asset="$1" state="$2" sdk="$3" stamp

    stamp="$(stamp_path "$asset")"

    (( ! FORCE )) && [ -s "$asset" ] && [ -f "$stamp" ] && [ "$(cat "$stamp")" = "$state" ] &&
        { [ -z "$sdk" ] || [ -z "$(find "$sdk" -type f -newer "$stamp" -print -quit 2> /dev/null)" ]; }
}

write_stamp() {
    local stamp

    stamp="$(stamp_path "$1")"
    mkdir -p "$(dirname "$stamp")" && printf '%s\n' "$2" > "$stamp"
}

install_asset() {
    local source="$1" destination="$2"

    if [ -f "$destination" ] && cmp -s "$source" "$destination"; then
        return 0
    fi

    mkdir -p "$(dirname "$destination")" &&
        cp "$source" "$destination.tmp" &&
        mv "$destination.tmp" "$destination"
}

submodule_url() {
    git -C "$ROOT" config -f .gitmodules "submodule.$1.url" 2> /dev/null
}

submodule_revision() {
    git -C "$ROOT" ls-files -s -- "assets/deps/$1" 2> /dev/null | awk '$1 == "160000" { print $2 }'
}

fetch_json() {
    local dir="$DEPS/json" file="$DEPS/json/json.h" stamp="$DEPS/json/.release" current tag

    current="$(cat "$stamp" 2> /dev/null)"
    tag="$(curl -fsSIL --connect-timeout 20 --max-time 60 -o /dev/null -w '%{url_effective}' "$JSON_RELEASES/latest" 2> /dev/null)"
    tag="${tag##*/tag/}"

    if [[ -z "$tag" || "$tag" == http* ]]; then
        if [ -f "$file" ]; then
            log_warn "Could not check nlohmann json for a new release; keeping ${current:-the existing copy}"
            return 0
        fi

        log_error "Could not find the latest nlohmann json release"
        return 1
    fi

    if [ -f "$file" ] && [ "$current" = "$tag" ]; then
        log_info "nlohmann json $tag is up to date"
        return 0
    fi

    log_progress "Downloading nlohmann json $tag..."
    mkdir -p "$dir" || return 1

    if ! curl -fsSL --connect-timeout 20 --max-time 300 --retry 3 -o "$file.part" "$JSON_RELEASES/download/$tag/json.hpp"; then
        rm -f "$file.part"
        log_error "Failed to download nlohmann json $tag"
        return 1
    fi

    mv -f "$file.part" "$file" && printf '%s\n' "$tag" > "$stamp" || return 1
    log_success "nlohmann json $tag"
}

sync_checkout() {
    local name="$1" dir="$2" lock="$DEPS/.$1.lock" backup

    (
        if command -v flock >/dev/null 2>&1; then
            flock 9 || exit 1
        fi

        if [ -n "$(git -C "$dir" status --porcelain --untracked-files=no 2>/dev/null)" ]; then
            backup="$ROOT/output/dep-backups"
            mkdir -p "$backup" || exit 1
            git -C "$dir" diff HEAD > "$backup/$name.$(date +%Y%m%d-%H%M%S).patch" 2>/dev/null
            git -C "$dir" reset --quiet --hard || exit 1
        fi

        git -C "$dir" fetch --quiet --depth 1 origin HEAD || exit 1
        git -C "$dir" reset --quiet --hard FETCH_HEAD || exit 1
    ) 9>"$lock"
}

fetch_latest() {
    local name="$1" check="$2" override="${3-}"
    local dir="$DEPS/$name" repo head

    if [ -n "$override" ]; then
        log_info "Using $name from $override"
        return 0
    fi

    repo="$(submodule_url "$name")"

    if [ -z "$repo" ] || [ -z "$(submodule_revision "$name")" ]; then
        log_error "assets/deps/$name is not a submodule here; clone nexHEN with git"
        return 1
    fi

    if [ ! -e "$dir/.git" ]; then
        log_progress "Downloading $name..."

        if ! git -C "$ROOT" submodule update --init --force --quiet --depth 1 -- "assets/deps/$name"; then
            log_error "Failed to download $repo"
            return 1
        fi
    elif [ "$(git -C "$dir" remote get-url origin 2> /dev/null)" != "$repo" ]; then
        git -C "$ROOT" submodule sync --quiet -- "assets/deps/$name" || return 1
    fi

    head="$(git -C "$dir" rev-parse HEAD 2> /dev/null)"

    if ! remote_head "$repo"; then
        if [ ! -f "$dir/$check" ]; then
            log_error "Could not reach $repo and no usable $name exists"
            return 1
        fi

        log_warn "Could not check $name against $repo; keeping ${head:0:12}"
        return 0
    elif [ "$REMOTE_HEAD" = "$head" ] && [ -f "$dir/$check" ]; then
        log_info "$name ${head:0:12} is up to date"
        return 0
    elif (( ! FORCE )) && [ -n "$(git -C "$dir" status --porcelain --untracked-files=no 2> /dev/null)" ]; then
        log_warn "$name ${head:0:12} is behind $repo but has local changes; left as it is"
        return 0
    else
        log_progress "Updating $name from $repo..."

        if ! sync_checkout "$name" "$dir"; then
            if [ ! -f "$dir/$check" ]; then
                log_error "Failed to update $name and no usable copy exists"
                return 1
            fi

            log_warn "Could not update $name; keeping ${head:0:12}"
            return 0
        fi
    fi

    log_success "$name $(git -C "$dir" rev-parse --short HEAD 2> /dev/null)"
}

fetch_hde() {
    local dir="$DEPS/minhook"
    local patch="$ROOT/tools/hde64.patch"

    if [ -e "$dir/.git" ] && remote_head "$(submodule_url minhook)" &&
       [ "$REMOTE_HEAD" != "$(git -C "$dir" rev-parse HEAD 2> /dev/null)" ] &&
       git -C "$dir" apply --ignore-whitespace --reverse --check "$patch" 2> /dev/null; then
        git -C "$dir" apply --ignore-whitespace --reverse "$patch" || return 1
    fi

    fetch_latest minhook src/hde/hde64.c || return 1

    if git -C "$dir" apply --ignore-whitespace --check "$patch" 2> /dev/null; then
        git -C "$dir" apply --ignore-whitespace "$patch" || {
            log_error "Failed to apply tools/hde64.patch to MinHook"
            return 1
        }
    elif ! git -C "$dir" apply --ignore-whitespace --reverse --check "$patch" 2> /dev/null; then
        log_error "tools/hde64.patch no longer applies to MinHook $(git -C "$dir" rev-parse --short=12 HEAD)"
        return 1
    fi
}

fetch_elfldr() {
    fetch_latest elfldr headers/notify.h "${ELFLDR_DIR-}" || return 1

    if [ -n "${ELFLDR_LOCAL_DIR-}" ]; then
        log_info "Copying the local elfldr from $ELFLDR_LOCAL_DIR"
        (cd "$ELFLDR_LOCAL_DIR" && tar --exclude=.git --exclude=build --exclude=deps --exclude=stress-test -cf - .) |
            (cd "$DEPS/elfldr" && tar -xmf -) || return 1
        rm -rf "$DEPS/elfldr/build"
        find "$DEPS/elfldr" -type f \( -name '*.c' -o -name '*.h' -o -name 'Makefile*' \) -not -path '*/.git/*' -exec sed -i 's/\r$//' {} +
    fi
}

fetch_deps() {
    fetch_latest lib-ptrace headers/ptrace.h "${PTRACE_DIR-}" &&
        fetch_latest ps4-kstuff Makefile "${KSTUFF_DIR-}" &&
        fetch_latest NineS headers/nineS.hpp "${NINES_DIR-}" &&
        fetch_json &&
        fetch_hde &&
        fetch_latest tinyxml2 tinyxml2.h &&
        fetch_latest tiny-aes aes.c &&
        fetch_latest zlib inflate.c &&
        fetch_latest xz-embedded linux/lib/xz/xz_private.h &&
        fetch_elfldr
}

local_revision() {
    {
        git -C "$1" rev-parse HEAD
        git -C "$1" diff HEAD
        git -C "$1" status --porcelain
    } 2> /dev/null | sha256sum | cut -c1-12
}

make_service() (
    name="$1"; url="$2"; makefile="$3"; goal="$4"; destination="$PWD/$5"; source_dir="$6"; deps_mode="$7"
    temp_dir="$(mktemp -d)" || exit 1
    trap 'rm -rf -- "$temp_dir"' EXIT

    if [ -n "$source_dir" ]; then
        mkdir -p "$temp_dir/source" || exit 1
        (cd "$source_dir" && tar --exclude=.git --exclude=build --exclude=deps -cf - .) |
            (cd "$temp_dir/source" && tar -xf -) || exit 1
        find "$temp_dir/source" -type f \( -name '*.c' -o -name '*.h' -o -name 'Makefile*' \) -exec sed -i 's/\r$//' {} +
        git -C "$temp_dir/source" init -q &&
            git -C "$temp_dir/source" add -A > /dev/null &&
            git -C "$temp_dir/source" -c user.name=build -c user.email=build@localhost commit -q -m "local source" || exit 1
    elif ! git clone --quiet --depth 1 "$url" "$temp_dir/source"; then
        log_error "Could not download $url"
        exit 1
    fi

    make_env=()
    make_args=()

    case "$deps_mode" in
        env) make_env=("DEPS_DIR=$DEPS") ;;
        arg) make_args=("DEPS_DIR=$DEPS") ;;
    esac

    env -u MAKEFLAGS -u MFLAGS -u MAKELEVEL "${make_env[@]}" \
        make -C "$temp_dir/source" -f "$makefile" -j"$(nproc)" "${make_args[@]}" "$goal" > "$temp_dir/make.log" 2>&1 || {
        log_error "make failed while building $name"
        tail -n 20 "$temp_dir/make.log" | sed 's/^/    /'
        exit 1
    }

    install_asset "$temp_dir/source/$goal" "$destination" || {
        log_error "Could not install $5"
        exit 1
    }
)

build_service() {
    local name="$1" repo="$2" makefile="$3" goal="$4" source_dir="${5-}" deps_mode="${6-}"
    local asset="$ASSET_DIR/$name.elf" url="$DEPS_HOST/$repo.git" revision state

    if [ -n "$source_dir" ]; then
        revision="local-$(local_revision "$source_dir")"
    elif remote_head "$url"; then
        revision="$REMOTE_HEAD"
    else
        keep_existing "$asset" "Could not check $name against $url"
        return
    fi

    state="$revision $(deps_state)"

    if asset_current "$asset" "$state" "$SDK_DIR"; then
        log_info "$name ${revision:0:12} is up to date"
        return 0
    fi

    log_progress "Building $name ${revision:0:12}${source_dir:+ from $source_dir}..."

    if ! make_service "$name" "$url" "$makefile" "$goal" "$asset" "$source_dir" "$deps_mode"; then
        keep_existing "$asset" "Could not build $name"
        return
    fi

    write_stamp "$asset" "$state"
    log_success "Installed $asset"
}

build_services() {
    local console="$1"

    build_service ftpsrv "$FTPSRV_REPO" "Makefile.$console" "build/$console/ftpsrv_nxg-$console.elf" &&
        build_service klogsrv "$KLOGSRV_REPO" "Makefile.$console" "build/$console/klogsrv_nxg-$console.elf" &&
        build_service websrv "$WEBSRV_REPO" "Makefile.$console" "build/$console/websrv_nxg-$console.elf" "" env &&
        build_service shsrv "$SHSRV_REPO" "Makefile.$console" "build/$console/shsrv_nxg-$console.elf" "${SHSRV_LOCAL_DIR-}" env &&
        build_service rpcsrv "$RPCSRV_REPO" "Makefile.$console" "build/$console/rpcsrv-$console.elf" &&
        build_service gdbsrv "$GDBSRV_REPO" "Makefile.$console" "build/$console/gdbsrv_nxg-$console.elf"
}

build_elfldr() {
    local console="$1" elfldr_dir ptrace_dir make_log entry artifact destination
    shift

    elfldr_dir="$(cd "${ELFLDR_DIR:-$DEPS/elfldr}" && pwd)" || return 1
    ptrace_dir="$(cd "${PTRACE_DIR:-$DEPS/lib-ptrace}" && pwd)" || return 1
    make_log="$(mktemp)" || return 1

    if (( FORCE )) && [ -z "${ELFLDR_DIR-}" ]; then
        rm -rf -- "$elfldr_dir/build/$console"
    fi

    if ! make -C "$elfldr_dir" -j"$(nproc)" "PLATFORM=$console" "PTRACE_DIR=$ptrace_dir" all > "$make_log" 2>&1; then
        tail -n 20 "$make_log" | sed 's/^/    /'
        rm -f -- "$make_log"
        keep_existing "$ASSET_DIR/${1#*:}" "make failed while building the $console ELF loader"
        return
    fi

    rm -f -- "$make_log"

    for entry in "$@"; do
        artifact="$elfldr_dir/${entry%%:*}"
        destination="$ASSET_DIR/${entry#*:}"

        if [ -f "$destination" ] && cmp -s "$artifact" "$destination"; then
            log_info "${entry#*:} is up to date"
        elif install_asset "$artifact" "$destination"; then
            log_success "Installed $destination"
        else
            log_error "Could not install $artifact as $destination"
            return 1
        fi
    done
}

fetch_release() {
    local repo="$1" asset_re="$2" out_path="$3" tag asset_url

    tag="$(curl -fsSI --connect-timeout 10 --max-time 30 -o /dev/null -w '%{redirect_url}' "https://github.com/$repo/releases/latest" 2> /dev/null)"
    tag="${tag##*/}"

    if [ -z "$tag" ]; then
        keep_existing "$out_path" "Could not check the latest $repo release"
        return
    fi

    if asset_current "$out_path" "$tag" ""; then
        log_info "$repo $tag is up to date"
        return 0
    fi

    log_progress "Downloading $repo $tag..."

    asset_url="$(curl -fsSL --connect-timeout 20 --max-time 120 "https://api.github.com/repos/$repo/releases/tags/$tag" 2> /dev/null |
        grep -oE '"browser_download_url": "[^"]+"' |
        sed 's/.*: "//;s/"$//' |
        grep -E "$asset_re" |
        head -n1)"

    if [ -z "$asset_url" ]; then
        keep_existing "$out_path" "No asset matching '$asset_re' in $repo $tag"
        return
    fi

    mkdir -p "$(dirname "$out_path")" || return 1

    if ! curl -fsSL --connect-timeout 20 --max-time 600 --retry 3 -o "$out_path.part" "$asset_url" || [ ! -s "$out_path.part" ]; then
        rm -f "$out_path.part"
        keep_existing "$out_path" "Failed to download $asset_url"
        return
    fi

    mv -f "$out_path.part" "$out_path" || return 1
    write_stamp "$out_path" "$tag"
    log_success "Installed $out_path"
}

require_assets() {
    local file missing=0

    for file in "$@"; do
        if [ ! -s "$ASSET_DIR/$file" ]; then
            log_error "Missing prebuilt asset: $ROOT/$ASSET_DIR/$file"
            missing=1
        fi
    done

    return "$missing"
}

prerequisites_ps4() {
    build_elfldr ps4 build/ps4/elfldr_nxg-ps4.bin:elfldr-ps4.bin build/ps4/elfldr_nxg-ps4.elf:elfldr-ps4.elf &&
        build_service binldr "$BINLDR_REPO" Makefile.ps4 build/binldr.elf "" arg &&
        build_services ps4 &&
        require_assets elfldr-ps4.bin elfldr-ps4.elf binldr.elf ftpsrv.elf klogsrv.elf websrv.elf shsrv.elf \
            rpcsrv.elf gdbsrv.elf
}

prerequisites_ps5() {
    build_elfldr ps5 build/ps5/elfldr_nxg-ps5.elf:elfldr-ps5.elf &&
        build_services ps5 &&
        build_service rnps-dumper "$RNPS_DUMPER_REPO" Makefile bin/rnps-dumper-ps5.elf &&
        FORCE=0 fetch_release "$KSTUFF_NG_REPO" kstuff.elf "$ASSET_DIR/kstuff-ng.elf" &&
        require_assets elfldr-ps5.elf ftpsrv.elf klogsrv.elf websrv.elf shsrv.elf rpcsrv.elf gdbsrv.elf \
            rnps-dumper.elf kstuff-ng.elf
}

fetch_deps || exit 1

for platform in "${PLATFORMS[@]}"; do
    log_separator

    if (( FORCE )); then
        log_info "Rebuilding the $platform prerequisites..."
    else
        log_info "Checking the $platform prerequisites..."
    fi

    log_blank

    ASSET_DIR="assets/$platform"
    STAMP_DIR="$ROOT/output/$platform/prerequisites"
    sdk_var="${platform}_PAYLOAD_SDK"
    SDK_DIR="${!sdk_var}"

    "prerequisites_${platform,,}" || exit 1
done

log_separator
