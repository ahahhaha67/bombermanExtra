"""Boot the locally built X64 game in a QEMU window on macOS."""

from pathlib import Path
import shutil
import subprocess
import tempfile

PROJECT = Path(__file__).resolve().parents[1]
ESP = PROJECT / "esp"
VARIABLES_DIR = PROJECT / ".edk-build"
FIRMWARE_NAMES = ("edk2-x86_64-code.fd", "edk2-i386-vars.fd")


def find_firmware(qemu: Path) -> Path:
    for directory in (
        qemu.resolve().parent.parent / "share" / "qemu",
        qemu.parent.parent / "share" / "qemu",
        Path("/Applications/UTM.app/Contents/Resources/qemu"),
    ):
        if all((directory / name).is_file() for name in FIRMWARE_NAMES):
            return directory
    raise SystemExit("OVMF X64 firmware was not found in the QEMU installation or UTM.app.")


def qemu_value(path: Path) -> str:
    return str(path).replace(",", ",,")


def make_command(qemu: Path, firmware: Path, esp: Path, variables: Path) -> list[str]:
    code = firmware / FIRMWARE_NAMES[0]
    with variables.open("rb") as image:
        variables_format = "qcow2" if image.read(4) == b"QFI\xfb" else "raw"

    return [
        str(qemu), "-L", str(firmware),
        "-machine", "q35,i8042=off", "-accel", "tcg", "-m", "512M",
        "-device", "qemu-xhci", "-device", "usb-kbd",
        "-nic", "none", "-name", "Bomberman UEFI X64",
        "-drive", f"if=pflash,unit=0,format=raw,readonly=on,file={qemu_value(code)}",
        "-drive", f"if=pflash,unit=1,format={variables_format},file={qemu_value(variables)}",
        "-drive", f"format=raw,snapshot=on,file=fat:{qemu_value(esp)}",
        "-audiodev", "coreaudio,id=bmaudio",
        "-device", "ich9-intel-hda", "-device", "hda-output,audiodev=bmaudio",
        "-display", "cocoa",
    ]


def main() -> int:
    executable = shutil.which("qemu-system-x86_64")
    if executable is None:
        raise SystemExit("QEMU was not found. Install it in Terminal with: brew install qemu")
    if not (ESP / "EFI" / "BOOT" / "BOOTX64.EFI").is_file():
        raise SystemExit("Build the game with the VS Code task Bomberman: Build X64.")

    qemu = Path(executable)
    firmware = find_firmware(qemu)
    VARIABLES_DIR.mkdir(exist_ok=True)
    variables = VARIABLES_DIR / FIRMWARE_NAMES[1]
    if not variables.exists():
        with tempfile.TemporaryDirectory(dir=VARIABLES_DIR) as temporary:
            initial = Path(temporary) / variables.name
            shutil.copyfile(firmware / variables.name, initial)
            try:
                variables.hardlink_to(initial)
            except FileExistsError:
                pass
    return subprocess.run(make_command(qemu, firmware, ESP, variables), check=False).returncode


if __name__ == "__main__":
    raise SystemExit(main())
