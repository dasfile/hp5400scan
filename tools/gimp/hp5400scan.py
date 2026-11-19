# SPDX-License-Identifier: GPL-2.0-or-later
# GIMP 2.10 Python-Fu plug-in for hp5400scan.exe
from gimpfu import *
import os
import shutil
import subprocess
import tempfile

MODES = ["color", "gray", "lineart"]


def _candidate_paths():
    here = os.path.dirname(os.path.abspath(__file__))
    return [
        os.path.normpath(os.path.join(here, "hp5400scan.exe")),
        os.path.normpath(os.path.join(here, "..", "hp5400scan.exe")),
        os.path.normpath(os.path.join(here, "..", "..", "hp5400scan.exe")),
    ]


def _exe_path():
    env = os.environ.get("HP5400SCAN_EXE")
    if env and os.path.isfile(env):
        return env
    for path in _candidate_paths():
        if os.path.isfile(path):
            return path
    return shutil.which("hp5400scan.exe") or _candidate_paths()[0]


def _icc_path(explicit):
    if explicit:
        path = os.path.expanduser(explicit.strip().strip('"'))
        if os.path.isfile(path):
            return path
        gimp.message(
            "ICC profile not found:\n" + path +
            "\n\nLeave the field empty for built-in curves."
        )
        return None
    env = os.environ.get("HP5400SCAN_ICC")
    if env and os.path.isfile(env):
        return env
    return ""


def hp5400_scan(dpi, mode_index, area, icc):
    exe = _exe_path()
    if not os.path.isfile(exe):
        gimp.message(
            "hp5400scan.exe not found.\n\n"
            "Set HP5400SCAN_EXE to the full path of hp5400scan.exe\n"
            "or run tools\\install_gimp_plugin.ps1 again.\n\n"
            "Searched:\n" + "\n".join(_candidate_paths())
        )
        return

    icc = _icc_path(icc)
    if icc is None:
        return

    mode = MODES[mode_index]
    fd, out_path = tempfile.mkstemp(prefix="hp5400_", suffix=".png")
    os.close(fd)
    try:
        os.unlink(out_path)
    except OSError:
        pass

    cmd = [
        exe,
        "--scan",
        "--dpi", str(int(dpi)),
        "--mode", mode,
        "--area", area,
        "--output", out_path,
        "--verbose",
    ]
    if icc:
        cmd += ["--icc", icc]

    try:
        # 0x08000000 = CREATE_NO_WINDOW
        proc = subprocess.Popen(
            cmd,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            creationflags=0x08000000,
        )
        output = proc.communicate()[0]
    except Exception as exc:
        gimp.message("hp5400scan failed to start:\n%s" % exc)
        return

    if proc.returncode != 0 or not os.path.isfile(out_path):
        gimp.message(
            "hp5400scan failed (exit %s):\n%s"
            % (proc.returncode, output[-4000:])
        )
        return

    image = pdb.gimp_file_load(out_path, out_path)
    pdb.gimp_display_new(image)


register(
    "hp5400-scan",
    "Scan with HP ScanJet 5470c",
    "Scan with hp5400scan.exe and open the result in GIMP",
    "hp5400scan",
    "GPLv2+",
    "2026",
    "<Image>/Filters/HP5400/Scan...",
    "",
    [
        (PF_INT, "dpi", "DPI", 300),
        (PF_OPTION, "mode", "Mode", 0, MODES),
        (PF_STRING, "area", "Area x,y,w,h (mm)", "0,0,216,297"),
        (PF_STRING, "icc", "ICC profile (optional)", ""),
    ],
    [],
    hp5400_scan,
)

main()
