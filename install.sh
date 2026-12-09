#!/bin/sh
set -eu

repo_url=https://github.com/Abinsanth/brick-breaker-game
version=${BRICK_BREAKER_VERSION:-}
install_dir=${BRICK_BREAKER_INSTALL_DIR:-"${HOME:?Set HOME or BRICK_BREAKER_INSTALL_DIR}/.local/bin"}

fail() {
    printf 'brick-breaker: %s\n' "$*" >&2
    exit 1
}

download() {
    curl -q -fsSL --proto '=https' --proto-redir '=https' --connect-timeout 10 --max-time 60 "$@"
}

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

if [ -z "$version" ]; then
    latest=$(download -o /dev/null -w '%{url_effective}' "$repo_url/releases/latest") ||
        fail "Could not find a stable release. See $repo_url/releases."
    case "$latest" in
        "$repo_url/releases/tag/"*) version=${latest##*/} ;;
        *) fail "Could not find a stable release. See $repo_url/releases." ;;
    esac
fi
printf '%s\n' "$version" | LC_ALL=C grep -Eq '^v[0-9]+\.[0-9]+\.[0-9]+$' ||
    fail "Expected a stable version such as v1.2.3."

case "$install_dir" in
    /*) ;;
    *) install_dir=$PWD/$install_dir ;;
esac
destination=$install_dir/brick-breaker
mkdir -p "$install_dir" || fail "Could not create $install_dir."
[ ! -d "$destination" ] || fail "The install destination is a directory: $destination"

# Stage on the destination filesystem so the verified binary replaces the old one in a rename.
workdir=$(mktemp -d "$install_dir/.brick-breaker.XXXXXX") || fail "Could not stage the download."
trap 'rm -rf "$workdir"' EXIT
trap 'exit 1' HUP INT TERM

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

chmod 755 "$workdir/binary" || fail "Could not make $asset executable."
mv -f "$workdir/binary" "$destination" || fail "Could not install at $destination."
printf 'Installed brick-breaker %s to %s\n' "$version" "$destination"
append_path_config() {
    profile=$1
    shell_kind=$2
    marker='# Brick Breaker installer PATH'
    if [ -e "$profile" ]; then
        [ -f "$profile" ] && [ -r "$profile" ] || return 1
        if grep -Fqx "$marker" "$profile"; then
            return 0
        fi
    fi

    {
        printf '\n%s\n' "$marker"
        if [ "$shell_kind" = fish ]; then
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
    } >> "$profile"
}

configure_path() {
    login_shell=${SHELL:-}
    case ${login_shell##*/} in
        zsh)
            config_dir=${ZDOTDIR:-$HOME}
            mkdir -p "$config_dir" && append_path_config "$config_dir/.zshrc" zsh
            ;;
        bash)
            login_profile=$HOME/.bash_profile
            for candidate in "$HOME/.bash_profile" "$HOME/.bash_login" "$HOME/.profile"; do
                if [ -e "$candidate" ]; then
                    login_profile=$candidate
                    break
                fi
            done
            append_path_config "$HOME/.bashrc" bash &&
                append_path_config "$login_profile" bash
            ;;
        fish)
            config_dir=${XDG_CONFIG_HOME:-$HOME/.config}/fish/conf.d
            mkdir -p "$config_dir" &&
                append_path_config "$config_dir/brick-breaker-path.fish" fish
            ;;
        *) return 1 ;;
    esac
}

case ":${PATH:-}:" in
    *":$install_dir:"*) printf 'Run: brick-breaker\n' ;;
    *)
        if [ "${BRICK_BREAKER_NO_MODIFY_PATH:-0}" != 1 ] &&
            [ -n "${HOME:-}" ] && [ "$install_dir" = "$HOME/.local/bin" ] &&
            configure_path; then
            printf 'Open a new terminal, then run: brick-breaker\n'
        else
            printf 'Run "%s" directly, or add "%s" to your PATH.\n' "$destination" "$install_dir"
        fi
        ;;
esac
