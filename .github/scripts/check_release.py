"""Exercise a native release asset through the installer and a pseudo-terminal."""

import errno
import fcntl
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


def check_install(asset):
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        tools = root / "tools"
        tools.mkdir()
        fixture = root / "downloads"
        fixture.mkdir()
        shutil.copyfile(asset, fixture / asset.name)
        checksum = asset.with_name(asset.name + ".sha256")
        shutil.copyfile(checksum, fixture / checksum.name)

        # Serve the locally packaged files using the installer's real URL and curl arguments.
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
        printf 'https://github.com/Abinsanth/brick-breaker-game/releases/tag/v1.2.3'
        ;;
    https://github.com/Abinsanth/brick-breaker-game/releases/download/v1.2.[34]/*)
        cp "$FIXTURE/${1##*/}" "$output"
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
            "BRICK_BREAKER_INSTALL_DIR": str(destination),
            "BRICK_BREAKER_VERSION": "",
            "BRICK_BREAKER_NO_MODIFY_PATH": "0",
        }

        subprocess.run(["sh", "install.sh"], env=env, check=True)
        original = binary.read_bytes()
        assert original == asset.read_bytes()
        smoke(str(binary), "xterm-256color")
        smoke(str(binary), "vt100")

        env["BRICK_BREAKER_VERSION"] = "v1.2.4"
        subprocess.run(["sh", "install.sh"], env=env, check=True)
        assert binary.read_bytes() == original

        check_path_setup(root, env)

        (fixture / asset.name).write_bytes(b"corrupt download")
        failure = subprocess.run(["sh", "install.sh"], env=env, capture_output=True)
        assert failure.returncode != 0 and b"SHA-256 mismatch" in failure.stderr
        assert binary.read_bytes() == original
        assert list(destination.iterdir()) == [binary]


if __name__ == "__main__":
    check_install(Path(sys.argv[1]))
    print("Passed installation, PATH setup, color and monochrome launch, reinstall, and corrupt download recovery.")
