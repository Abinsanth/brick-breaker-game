#!/bin/sh
set -eu

repo_url=https://github.com/Abinsanth/brick-breaker-game
marker='# Brick Breaker installer PATH'
profile_tmp=

fail() {
    printf 'brick-breaker: %s\n' "$*" >&2
    exit 1
}

download() {
    curl -q -fsSL --proto '=https' --proto-redir '=https' --connect-timeout 10 --max-time 60 "$@"
}

stable_version() {
    case "$1" in
        ''|*[!v0-9.]*) return 1 ;;
    esac
    printf '%s\n' "$1" | LC_ALL=C grep -Eq '^v[0-9]+\.[0-9]+\.[0-9]+$'
}

latest_version() {
    latest=$(download -o /dev/null -w '%{url_effective}' "$repo_url/releases/latest") ||
        fail "Could not find a stable release. See $repo_url/releases."
    case "$latest" in
        "$repo_url/releases/tag/"*) found=${latest##*/} ;;
        *) fail "Could not find a stable release. See $repo_url/releases." ;;
    esac
    stable_version "$found" || fail "GitHub returned an unsupported release version."
    printf '%s\n' "$found"
}

set_destination() {
    install_dir=$1
    case "$install_dir" in
        /*) ;;
        *) install_dir=$PWD/$install_dir ;;
    esac
    destination=$install_dir/brick-breaker
    receipt=$install_dir/.brick-breaker-install
}

cleanup() {
    if [ -n "$profile_tmp" ]; then
        rm -f "$profile_tmp"
    fi
    rm -rf "$workdir"
}

start_work() {
    # Install, update, and uninstall share the same destination and receipt.
    workdir=$install_dir/.brick-breaker-work
    mkdir -m 700 "$workdir" ||
        fail "Could not create $workdir. Check permissions or wait for another install operation."
    trap cleanup EXIT
    trap 'exit 1' HUP INT TERM
}

require_installation() {
    case "$1" in
        /*/brick-breaker) set_destination "${1%/*}" ;;
        *) fail "Could not identify the installed executable." ;;
    esac
    [ -f "$receipt" ] && [ ! -L "$receipt" ] && [ -f "$destination" ] ||
        fail "Run this command from a copy installed with the curl installer."
}

install_release() {
    version=$1
    case "$(uname -s)" in
        Darwin) os=macos ;;
        Linux) os=linux ;;
        *) fail "Supported operating systems are macOS and Linux." ;;
    esac
    case "$(uname -m)" in
        arm64|aarch64) arch=arm64 ;;
        x86_64|amd64) arch=x86_64 ;;
        *) fail "Supported CPU architectures are ARM64 and x86-64." ;;
    esac

    asset=brick-breaker-$os-$arch
    url=$repo_url/releases/download/$version/$asset
    download -o "$workdir/binary" "$url" || fail "Could not download $asset for $version."
    download -o "$workdir/checksum" "$url.sha256" || fail "Could not download the checksum for $asset."

    read -r expected _ < "$workdir/checksum" || fail "Could not read the checksum for $asset."
    printf '%s\n' "$expected" | LC_ALL=C grep -Eq '^[0-9a-f]{64}$' ||
        fail "Invalid SHA-256 checksum for $asset."
    if command -v sha256sum >/dev/null 2>&1; then
        actual=$(sha256sum < "$workdir/binary") || fail "Could not hash $asset."
    else
        actual=$(shasum -a 256 < "$workdir/binary") || fail "Could not hash $asset."
    fi
    [ "${actual%% *}" = "$expected" ] || fail "SHA-256 mismatch for $asset."

    [ ! -d "$destination" ] || fail "The install destination is a directory: $destination"
    [ ! -L "$receipt" ] || fail "The installation record is a symbolic link: $receipt"
    chmod 755 "$workdir/binary" || fail "Could not make $asset executable."
    touch "$receipt" || fail "Could not create $receipt."
    mv -f "$workdir/binary" "$destination" || fail "Could not install at $destination."
    printf 'Installed brick-breaker %s to %s\n' "$version" "$destination"
}

path_block() {
    printf '%s\n' "$marker"
    if [ "$1" = fish ]; then
        cat <<'FISH'
if not contains -- "$HOME/.local/bin" $PATH
    set -gx PATH "$HOME/.local/bin" $PATH
end
FISH
    else
        cat <<'SHELL_CONFIG'
case ":${PATH:-}:" in
    *":$HOME/.local/bin:"*) ;;
    *) export PATH="$HOME/.local/bin${PATH:+:$PATH}" ;;
esac
SHELL_CONFIG
    fi
}

resolve_profile() {
    profile_path=$1
    case "$profile_path" in
        /*) ;;
        *) profile_path=$PWD/$profile_path ;;
    esac
    links=0
    while [ -L "$profile_path" ]; do
        [ "$links" -lt 32 ] || return 1
        link=$(readlink "$profile_path") || return 1
        case "$link" in
            /*) profile_path=$link ;;
            *) profile_path=${profile_path%/*}/$link ;;
        esac
        links=$((links + 1))
    done
    case "$profile_path" in
        *'
'*) return 1 ;;
    esac
    printf '%s\n' "$profile_path"
}

record_profile() {
    entry=$2:$1
    grep -Fqx "$entry" "$receipt" || printf '%s\n' "$entry" >> "$receipt"
}

append_path_config() {
    profile=$(resolve_profile "$1") || return 1
    if [ -e "$profile" ]; then
        [ -f "$profile" ] && [ -r "$profile" ] || return 1
        if grep -Fqx "$marker" "$profile"; then
            record_profile "$profile" "$2"
            return
        fi
    fi

    record_profile "$profile" "$2" || return 1
    { printf '\n'; path_block "$2"; } >> "$profile"
}

record_legacy_path() {
    [ -f "$1" ] && grep -Fqx "$marker" "$1" || return 0
    legacy=$(resolve_profile "$1") && record_profile "$legacy" "$2"
}

record_legacy_paths() {
    for candidate in "$HOME/.bashrc" "$HOME/.bash_profile" "$HOME/.bash_login" \
        "$HOME/.profile" "$HOME/.zshrc" "${ZDOTDIR:-$HOME}/.zshrc"; do
        record_legacy_path "$candidate" sh || return 1
    done
    record_legacy_path "${XDG_CONFIG_HOME:-$HOME/.config}/fish/conf.d/brick-breaker-path.fish" fish
}

configure_path() {
    login_shell=${SHELL:-}
    case ${login_shell##*/} in
        zsh)
            config_dir=${ZDOTDIR:-$HOME}
            mkdir -p "$config_dir" && append_path_config "$config_dir/.zshrc" sh
            ;;
        bash)
            login_profile=$HOME/.bash_profile
            for candidate in "$HOME/.bash_profile" "$HOME/.bash_login" "$HOME/.profile"; do
                if [ -e "$candidate" ]; then
                    login_profile=$candidate
                    break
                fi
            done
            append_path_config "$HOME/.bashrc" sh &&
                append_path_config "$login_profile" sh
            ;;
        fish)
            config_dir=${XDG_CONFIG_HOME:-$HOME/.config}/fish/conf.d
            mkdir -p "$config_dir" &&
                append_path_config "$config_dir/brick-breaker-path.fish" fish
            ;;
        *) return 1 ;;
    esac
}

remove_path_config() {
    # Compare the entire generated block to preserve user-written PATH lines.
    profile=$(resolve_profile "$1") || return 1
    [ -e "$profile" ] || return 0
    [ -f "$profile" ] && [ -r "$profile" ] || return 1
    grep -Fqx "$marker" "$profile" || return 0

    path_block "$2" > "$workdir/path-block" || return 1
    profile_tmp=$(mktemp "${profile%/*}/.brick-breaker-path.XXXXXX") || return 1
    cp -p "$profile" "$profile_tmp" || return 1
    awk '
        NR == FNR { block[++size] = $0; next }
        {
            if ($0 == block[matched + 1]) {
                if (++matched == size) matched = 0
                next
            }
            for (i = 1; i <= matched; ++i) print block[i]
            matched = 0
            if ($0 == block[1]) matched = 1
            else print
        }
        END { for (i = 1; i <= matched; ++i) print block[i] }
    ' "$workdir/path-block" "$profile" > "$profile_tmp" || return 1
    if cmp -s "$profile" "$profile_tmp"; then
        rm -f "$profile_tmp" || return 1
    elif [ "$2" = fish ] && ! grep -q '[^[:space:]]' "$profile_tmp"; then
        rm -f "$profile" "$profile_tmp" || return 1
    else
        mv -f "$profile_tmp" "$profile" || return 1
    fi
    profile_tmp=
}

install_game() {
    version=${BRICK_BREAKER_VERSION:-}
    if [ -z "$version" ]; then
        version=$(latest_version) || exit 1
    fi
    stable_version "$version" || fail "Expected a stable version such as v1.2.3."

    set_destination "${BRICK_BREAKER_INSTALL_DIR:-"${HOME:?Set HOME or BRICK_BREAKER_INSTALL_DIR}/.local/bin"}"
    mkdir -p "$install_dir" || fail "Could not create $install_dir."
    start_work
    install_release "$version"

    default_destination=0
    if [ -n "${HOME:-}" ] && [ "$install_dir" -ef "$HOME/.local/bin" ]; then
        default_destination=1
        record_legacy_paths || fail "Could not record existing installer PATH entries."
    fi

    case ":${PATH:-}:" in
        *":$install_dir:"*) printf 'Run: brick-breaker\n' ;;
        *)
            if [ "${BRICK_BREAKER_NO_MODIFY_PATH:-0}" != 1 ] &&
                [ "$default_destination" = 1 ] && configure_path; then
                printf 'Open a new terminal, then run: brick-breaker\n'
            else
                printf 'Run "%s" directly, or add "%s" to your PATH.\n' "$destination" "$install_dir"
            fi
            ;;
    esac
}

update_game() {
    current=$1
    stable_version "$current" || fail "Install a published release before using --update."
    require_installation "$2"
    newest=$(latest_version) || exit 1
    if ! awk -v current="${current#v}" -v newest="${newest#v}" 'BEGIN {
        split(current, a, "."); split(newest, b, ".")
        for (i = 1; i <= 3; ++i)
            if (a[i] + 0 != b[i] + 0) exit !(b[i] + 0 > a[i] + 0)
        exit 1
    }'; then
        printf 'brick-breaker %s is up to date (latest release: %s).\n' "$current" "$newest"
        return
    fi

    printf 'Update brick-breaker from %s to %s? [y/N] ' "$current" "$newest"
    answer=
    read -r answer || answer=
    case "$answer" in
        y|Y|yes|YES|Yes)
            start_work
            require_installation "$2"
            installed_version=$("$destination" --version) ||
                fail "The installed binary changed. Run --update again."
            [ "$installed_version" = "brick-breaker $current" ] ||
                fail "The installed version changed. Run --update again."
            install_release "$newest"
            ;;
        *) printf 'Update canceled.\n' ;;
    esac
}

uninstall_game() {
    require_installation "$1"
    start_work
    require_installation "$1"
    while IFS= read -r entry; do
        case "$entry" in
            sh:/*|fish:/*)
                remove_path_config "${entry#*:}" "${entry%%:*}" ||
                    fail "Could not remove the PATH entry from ${entry#*:}."
                ;;
        esac
    done < "$receipt"
    rm -f "$destination" "$receipt" || fail "Could not remove $destination."
    printf 'Uninstalled brick-breaker. Open a new terminal to reload PATH.\n'
}

case "${1:-}" in
    '') install_game ;;
    --update) update_game "$2" "$3" ;;
    --uninstall) uninstall_game "$3" ;;
    *) fail "Unknown installer option: $1" ;;
esac
