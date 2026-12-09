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
        }

        subprocess.run(["sh", "install.sh"], env=env, check=True)
        original = binary.read_bytes()
        assert original == asset.read_bytes()
        smoke(str(binary), "xterm-256color")
        smoke(str(binary), "vt100")

        env["BRICK_BREAKER_VERSION"] = "v1.2.4"
        subprocess.run(["sh", "install.sh"], env=env, check=True)
        assert binary.read_bytes() == original

        (fixture / asset.name).write_bytes(b"corrupt download")
        failure = subprocess.run(["sh", "install.sh"], env=env, capture_output=True)
        assert failure.returncode != 0 and b"SHA-256 mismatch" in failure.stderr
        assert binary.read_bytes() == original
        assert list(destination.iterdir()) == [binary]


if __name__ == "__main__":
    check_install(Path(sys.argv[1]))
    print("Passed installation, color and monochrome launch, reinstall, and corrupt download recovery.")
