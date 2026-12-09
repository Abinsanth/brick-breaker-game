"""Exercise a native release asset through the installer and a pseudo-terminal."""

import errno
import fcntl
import hashlib
import os
from pathlib import Path
import pty
import select
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import termios
import time


def smoke(binary, term):
    pid, fd = pty.fork()
    if pid == 0:
        fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 80, 0, 0))
        os.environ["TERM"] = term
        os.execv(binary, [binary])

    output = b""
    sent_quit = False
    try:
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            if select.select([fd], [], [], 0.05)[0]:
                try:
                    output += os.read(fd, 4096)
                except OSError as error:
                    if error.errno != errno.EIO:
                        raise
            if not sent_quit and b"New Game" in output:
                os.write(fd, b"q")
                sent_quit = True
            done, status = os.waitpid(pid, os.WNOHANG)
            if done:
                pid = None
                if sent_quit and os.WIFEXITED(status) and os.WEXITSTATUS(status) == 0:
                    return
                raise RuntimeError(f"{term}: game exited before the smoke check: {output!r}")
        raise RuntimeError(f"{term}: game did not exit on Q: {output!r}")
    finally:
        if pid is not None:
            os.kill(pid, signal.SIGKILL)
            os.waitpid(pid, 0)
        os.close(fd)


def check_path_setup(root, installer_env):
    for shell in ("bash", "zsh", "fish"):
        executable = shutil.which(shell)
        if executable is None:
            continue

        home = root / (shell + " home")
        home.mkdir()
        shell_env = {
            **installer_env,
            "HOME": str(home),
            "SHELL": executable,
            "ZDOTDIR": str(home / "zsh"),
            "XDG_CONFIG_HOME": str(home / "config"),
            "BRICK_BREAKER_INSTALL_DIR": "",
            "BRICK_BREAKER_NO_MODIFY_PATH": "1",
        }

        if shell == "bash":
            profiles = (home / ".bashrc", home / ".profile")
        elif shell == "zsh":
            profiles = (home / "zsh/.zshrc",)
        else:
            profiles = (home / "config/fish/conf.d/brick-breaker-path.fish",)

        # Preserve existing configuration, including a Bash login shell that uses .profile.
        original = b"# existing user configuration\n"
        if shell != "fish":
            original += b'export PATH="/example:$PATH"\n'
        for profile in profiles:
            profile.parent.mkdir(parents=True, exist_ok=True)
            profile.write_bytes(original)

        subprocess.run(["sh", "install.sh"], env=shell_env, check=True)
        assert all(profile.read_bytes() == original for profile in profiles)

        shell_env["BRICK_BREAKER_NO_MODIFY_PATH"] = "0"
        subprocess.run(["sh", "install.sh"], env=shell_env, check=True)
        written = [profile.read_bytes() for profile in profiles]
        assert all(data.startswith(original) for data in written)
        assert all(data.count(b"# Brick Breaker installer PATH") == 1 for data in written)

        for flags in (("-ic", "-lic") if shell == "bash" else ("-ic",)):
            resolved = subprocess.check_output(
                [executable, flags, "command -v brick-breaker"],
                env=shell_env, stdin=subprocess.DEVNULL, stderr=subprocess.PIPE,
            )
            assert Path(os.fsdecode(resolved.strip())) == home / ".local/bin/brick-breaker"

        subprocess.run(["sh", "install.sh"], env=shell_env, check=True)
        assert [profile.read_bytes() for profile in profiles] == written
        binary = home / ".local/bin/brick-breaker"
        subprocess.run([binary, "--uninstall"], env=shell_env, check=True)
        assert not binary.exists()
        assert not (binary.parent / ".brick-breaker-install").exists()
        assert all(profile.read_bytes().strip() == original.strip() for profile in profiles)
        for flags in (("-ic", "-lic") if shell == "bash" else ("-ic",)):
            path_cmd = "string join : $PATH" if shell == "fish" else 'printf "%s\\n" "$PATH"'
            remaining = subprocess.check_output(
                [executable, flags, path_cmd],
                env=shell_env, stdin=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
            )
            assert str(binary.parent) not in remaining.strip().split(os.pathsep), remaining


def check_legacy_path(root, installer_env):
    home = root / "legacy home"
    config = home / "custom zsh"
    config.mkdir(parents=True)
    actual = home / "shared config"
    profile = config / ".zshrc"
    profile.symlink_to(actual)
    original = b'# Existing shell settings\nexport PATH="/example:$PATH"\n'
    actual.write_bytes(original + b'''\n# Brick Breaker installer PATH
case ":${PATH:-}:" in
    *":$HOME/.local/bin:"*) ;;
    *) export PATH="$HOME/.local/bin${PATH:+:$PATH}" ;;
esac
''')
    env = {
        **installer_env,
        "HOME": str(home),
        "SHELL": "/bin/zsh",
        "ZDOTDIR": str(config),
        "PATH": str(home / ".local/bin") + os.pathsep + installer_env["PATH"],
        "BRICK_BREAKER_INSTALL_DIR": "",
    }
    subprocess.run(["sh", "install.sh"], env=env, check=True)
    binary = home / ".local/bin/brick-breaker"
    env["ZDOTDIR"] = str(home)
    subprocess.run([binary, "--uninstall"], env=env, check=True)
    assert profile.is_symlink() and actual.read_bytes().strip() == original.strip()
    assert not binary.exists()


def packaged_version(asset):
    asset.chmod(0o755)
    return subprocess.check_output([asset, "--version"], text=True).strip().split()[1]


def check_install(asset, update_asset):
    current = packaged_version(asset)
    newest = packaged_version(update_asset)

    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        tools = root / "tools"
        tools.mkdir()
        fixture = root / "downloads"
        for version, binary in ((current, asset), (newest, update_asset)):
            version_dir = fixture / version
            version_dir.mkdir(parents=True)
            shutil.copyfile(binary, version_dir / asset.name)
            checksum = version_dir / (asset.name + ".sha256")
            if version == current:
                shutil.copyfile(asset.with_name(checksum.name), checksum)
            else:
                digest = hashlib.sha256(binary.read_bytes()).hexdigest()
                checksum.write_text(f"{digest}  {asset.name}\n")

        # Serve local fixture assets at the exact URLs used by the installer.
        curl = tools / "curl"
        curl.write_text("""#!/bin/sh
set -eu
while [ "$#" -gt 1 ]; do
    case "$1" in
        -o) output=$2; shift 2 ;;
        -w|--proto|--proto-redir|--connect-timeout|--max-time) shift 2 ;;
        -q|-fsSL) shift ;;
        *) exit 2 ;;
    esac
done
case "$1" in
    https://github.com/Abinsanth/brick-breaker-game/releases/latest)
        printf 'https://github.com/Abinsanth/brick-breaker-game/releases/tag/%s' "$FAKE_LATEST"
        ;;
    https://github.com/Abinsanth/brick-breaker-game/releases/download/v*/*)
        cp "$FIXTURE/${1#*/releases/download/}" "$output"
        ;;
    *) exit 2 ;;
esac
""")
        curl.chmod(0o755)
        destination = root / "custom bin"
        binary = destination / "brick-breaker"
        env = {
            **os.environ,
            "PATH": str(tools) + os.pathsep + os.environ["PATH"],
            "FIXTURE": str(fixture),
            "FAKE_LATEST": current,
            "BRICK_BREAKER_INSTALL_DIR": str(destination),
            "BRICK_BREAKER_VERSION": "",
            "BRICK_BREAKER_NO_MODIFY_PATH": "0",
        }

        subprocess.run(["sh", "install.sh"], env=env, check=True)
        original = binary.read_bytes()
        assert original == asset.read_bytes()
        assert packaged_version(binary) == current
        assert b"--uninstall" in subprocess.check_output([binary, "--help"])
        assert subprocess.check_output([binary, "--verison"], text=True).strip().endswith(current)
        unknown = subprocess.run([binary, "--unknown"], capture_output=True)
        assert unknown.returncode == 2
        smoke(str(binary), "xterm-256color")
        smoke(str(binary), "vt100")

        env["BRICK_BREAKER_VERSION"] = current
        subprocess.run(["sh", "install.sh"], env=env, check=True)
        assert binary.read_bytes() == original
        check_path_setup(root, env)
        check_legacy_path(root, env)

        env["FAKE_LATEST"] = newest
        declined = subprocess.check_output([binary, "--update"], env=env, input=b"n\n")
        assert b"[y/N]" in declined and b"Update canceled" in declined
        assert binary.read_bytes() == original

        download = fixture / newest / asset.name
        download.write_bytes(b"corrupt download")
        failure = subprocess.run([binary, "--update"], env=env, input=b"y\n", capture_output=True)
        assert failure.returncode != 0 and b"SHA-256 mismatch" in failure.stderr
        assert binary.read_bytes() == original
        shutil.copyfile(update_asset, download)

        subprocess.run([binary, "--update"], env=env, input=b"y\n", check=True)
        assert packaged_version(binary) == newest
        assert binary.read_bytes() == update_asset.read_bytes()
        current_check = subprocess.check_output([binary, "--update"], env=env)
        assert b"is up to date" in current_check
        env["FAKE_LATEST"] = current
        assert b"is up to date" in subprocess.check_output([binary, "--update"], env=env)

        subprocess.run([binary, "--uninstall"], env=env, check=True)
        assert not list(destination.iterdir())


if __name__ == "__main__":
    check_install(Path(sys.argv[1]), Path(sys.argv[2]))
    print("Passed install, CLI options, terminal launch, update confirmation and recovery, and uninstall.")
