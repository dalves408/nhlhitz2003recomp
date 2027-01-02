"""Package the isolated current-branch Linux build. Run with Linux Python."""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tarfile
import tempfile
from recomplauncher_manifest import manifest

LAUNCHER = '''#!/bin/sh
set -eu
if [ "$(uname -m)" != x86_64 ]; then echo 'This test installer requires x86-64 Linux.' >&2; exit 1; fi
if ! command -v python3 >/dev/null 2>&1 || ! python3 -c 'import tkinter' >/dev/null 2>&1; then
  printf '%s\\n' 'Setup needs Python 3 and Tk.' 'Debian/Ubuntu: sudo apt install python3 python3-tk' 'Fedora: sudo dnf install python3 python3-tkinter' >&2
  exit 1
fi
HITZ_SETUP_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export HITZ_SETUP_DIR
setup_tmp=$(mktemp -d "${TMPDIR:-/tmp}/nhlhitz-setup.XXXXXXXX")
trap 'rm -rf -- "$setup_tmp"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
setup_line=$(awk '/^__HITZ_LINUX_ARCHIVE__$/ {print NR + 1; exit}' "$0")
tail -n +"$setup_line" "$0" | tar -xz -C "$setup_tmp"
python3 "$setup_tmp/setup.py" "$@"
exit 0
__HITZ_LINUX_ARCHIVE__
'''

PLAY = '''#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
GAME_ROOT=${HITZ_GAME_ROOT:-$ROOT}
case ${XDG_DATA_HOME:-} in
    /*) ;;
    *) export XDG_DATA_HOME="$HOME/.local/share" ;;
esac
# Portable layout: saves, settings, logs and caches live in <install folder>/data. Nothing goes to
# ~/.local/share or ~/.cache any more.
DATA="${NHLHITZ2003_DATA:-$GAME_ROOT/data}"
export NHLHITZ2003_DATA="$DATA"
CACHE="$DATA/cache"
mkdir -p "$DATA" "$CACHE"
# Files that older versions kept in ~/.local/share/nhlhitz2003 are moved here once. A file that exists in
# both places keeps the newer copy; the older copy goes to data/old-folder-backup, nothing is deleted.
OLD="${XDG_DATA_HOME:-$HOME/.local/share}/nhlhitz2003"
if [ -z "${RECOMPLAUNCHER_DATA:-}" ] && [ -d "$OLD" ] && [ "$OLD" != "$DATA" ] && [ ! -e "$DATA/.moved-from-old-folder" ]; then
    BACKUP="$DATA/old-folder-backup"
    for item in SaveData settings.ini keymap.ini logs texture_pack; do
        from="$OLD/$item"; to="$DATA/$item"
        [ -e "$from" ] || continue
        if [ -d "$from" ]; then
            find "$from" -type f | while IFS= read -r f; do
                rel=${f#"$from"/}
                if [ ! -e "$to/$rel" ]; then
                    mkdir -p "$(dirname "$to/$rel")" && mv "$f" "$to/$rel"
                elif [ "$f" -nt "$to/$rel" ]; then
                    mkdir -p "$(dirname "$BACKUP/$item/$rel")" && mv "$to/$rel" "$BACKUP/$item/$rel" && mv "$f" "$to/$rel"
                else
                    mkdir -p "$(dirname "$BACKUP/$item/$rel")" && mv "$f" "$BACKUP/$item/$rel"
                fi
            done
            find "$from" -depth -type d -empty -delete 2>/dev/null
        elif [ ! -e "$to" ]; then
            mv "$from" "$to"
        elif [ "$from" -nt "$to" ]; then
            mkdir -p "$BACKUP" && mv "$to" "$BACKUP/$item" && mv "$from" "$to"
        else
            mkdir -p "$BACKUP" && mv "$from" "$BACKUP/$item"
        fi
    done
    rmdir "$OLD" 2>/dev/null || true
    echo "Moved here from $OLD" > "$DATA/.moved-from-old-folder"
fi
mkdir -p "$DATA/logs"
export RECOMP_GL_VERTEX_UPLOAD=stream RECOMP_GL_VERTEX_INDEXED=1
export RECOMP_GL_TEXTURE_WATCH=1 RECOMP_GL_TEXTURE_WATCH_CLEAR_EVERY=8 RECOMP_GL_TEXTURE_WATCH_FAST=1
export RECOMP_GL_TEXTURE_INDEX=1 RECOMP_PB_IDLE_WAIT_US=100
export RECOMP_GL_SHADER_PREWARM="$CACHE/hitz_prewarm.txt"
export RECOMP_TEXPACK="$GAME_ROOT/texture_pack"
# RecompLauncher's Big Picture mode: always fullscreen, whatever the saved setting is.
if [ "${RECOMPLAUNCHER_MODE:-}" = bigpicture ]; then export RECOMP_GL_FULLSCREEN=1; fi
# The Python bundled for Setup and Settings puts its own libraries on LD_LIBRARY_PATH; the game needs none of
# them, so it gets the caller's original value back.
if [ -n "${HITZ_ORIG_LD_LIBRARY_PATH+x}" ]; then
    if [ -n "$HITZ_ORIG_LD_LIBRARY_PATH" ]; then export LD_LIBRARY_PATH="$HITZ_ORIG_LD_LIBRARY_PATH"; else unset LD_LIBRARY_PATH; fi
fi
cd "$ROOT/native"
# play.log is the latest launch, as on Windows; the ones before keep their date, the newest 9 (the names sort).
LOG="$DATA/logs/play.log"
[ ! -f "$LOG" ] || mv -f "$LOG" "$DATA/logs/play-$(date -r "$LOG" +%Y%m%d-%H%M%S).log"
ls -1 "$DATA/logs"/play-*.log 2>/dev/null | sort -r | tail -n +10 | while IFS= read -r f; do rm -f -- "$f"; done
{
    echo "NHL Hitz 20-03 @VERSION@ (Linux), started $(date)"
    uname -srm
    [ -r /etc/os-release ] && sed -n "s/^PRETTY_NAME=//p" /etc/os-release
    echo "Data folder: $DATA"
    [ -r "$DATA/settings.ini" ] && sed "s/^/  /" "$DATA/settings.ini"
    true
} > "$LOG" 2>&1
exec ./build-linux/nhl_hitz_2003 "$GAME_ROOT/game_files" "$@" >> "$LOG" 2>&1
'''

# Libraries that every Linux desktop has (or that must come from the system: glibc, the X server's and the
# GPU's). Everything else that Setup, Settings or the game load is shipped inside the AppImage.
SYSTEM_LIBS = re.compile(r'^(linux-vdso|ld-linux|libc|libm|libdl|libpthread|librt|libresolv|libz|libstdc\+\+|libgcc_s|'
                         r'libX11|libxcb|libXau|libXdmcp|libXext|libXrender|libfontconfig|libfreetype|libexpat|'
                         r'libpng16|libbz2|libbrotli\w*|libbsd|libmd|libssl|libcrypto|libGL\w*|libEGL)\.')

PYTHON_WRAPPER = '''#!/bin/sh
# Bundled Python 3 with Tk for Setup and Settings, so the system needs neither.
here=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
if [ -z "${HITZ_ORIG_LD_LIBRARY_PATH+x}" ]; then
  HITZ_ORIG_LD_LIBRARY_PATH=${LD_LIBRARY_PATH:-}
  export HITZ_ORIG_LD_LIBRARY_PATH
fi
LD_LIBRARY_PATH="$here/lib${HITZ_ORIG_LD_LIBRARY_PATH:+:$HITZ_ORIG_LD_LIBRARY_PATH}"
PYTHONHOME=$here PYTHONNOUSERSITE=1 PYTHONDONTWRITEBYTECODE=1
TCL_LIBRARY=$here/tcltk/tcl8.6 TK_LIBRARY=$here/tcltk/tk8.6
export LD_LIBRARY_PATH PYTHONHOME PYTHONNOUSERSITE PYTHONDONTWRITEBYTECODE TCL_LIBRARY TK_LIBRARY
exec "$here/bin/python3.12" -s "$@"
'''


def shared_deps(path):
    """name -> resolved path for each library `path` loads that is not a system one."""
    out = subprocess.check_output(['ldd', str(path)], text=True)
    deps = {}
    for name, target in re.findall(r'^\s*(\S+) => (/\S+)', out, re.M):
        if not SYSTEM_LIBS.match(name):
            deps[name] = Path(target).resolve()
    missing = re.findall(r'^\s*(\S+) => not found', out, re.M)
    if missing:
        raise SystemExit(f'{path}: missing {missing}')
    return deps


def bundle_python(root):
    """Python 3.12 (the build machine's), its standard library and Tcl/Tk, under root/python."""
    py = root / 'python'
    stdlib = Path('/usr/lib/python3.12')
    shutil.copytree(stdlib, py / 'lib/python3.12', symlinks=False, ignore=shutil.ignore_patterns(
        '__pycache__', 'test', 'tests', 'idlelib', 'turtledemo', 'ensurepip', 'lib2to3', 'pydoc_data',
        'config-3.12-*', 'dist-packages', 'site-packages', 'EXTERNALLY-MANAGED'))
    (py / 'bin').mkdir(parents=True)
    shutil.copy2(Path('/usr/bin/python3.12').resolve(), py / 'bin/python3.12')
    wrapper = py / 'bin/python3'
    wrapper.write_text(PYTHON_WRAPPER)
    wrapper.chmod(0o755)
    libs = {}
    for module in (py / 'lib/python3.12/lib-dynload').glob('_tkinter*.so'):
        libs.update(shared_deps(module))
    for path in list(libs.values()):
        libs.update(shared_deps(path))
    if not any(name.startswith('libtk8') for name in libs):
        raise SystemExit('Tk not found: install python3-tk on the build machine')
    (py / 'lib').mkdir(exist_ok=True)
    for name, path in libs.items():
        shutil.copy2(path, py / 'lib' / name)
    shutil.copytree('/usr/share/tcltk', py / 'tcltk', symlinks=False)
    for license_file in ('/usr/share/doc/python3.12/copyright', '/usr/share/doc/tcl8.6/copyright', '/usr/share/doc/tk8.6/copyright'):
        if Path(license_file).is_file():
            (root / 'player/LICENSES').mkdir(parents=True, exist_ok=True)
            shutil.copyfile(license_file, root / 'player/LICENSES' / (Path(license_file).parent.name + '-copyright.txt'))
    return sorted(libs)


def bundle_7zip(root, source):
    """7-Zip for the texture pack, found on PATH as 7zz."""
    tools = root / 'tools'
    (tools / '7zip').mkdir(parents=True)
    for name in ('7z', '7z.so'):
        shutil.copy2(source / name, tools / '7zip' / name)
    (tools / 'bin').mkdir()
    launcher = tools / 'bin/7zz'
    launcher.write_text('#!/bin/sh\nexec "$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)/7zip/7z" "$@"\n')
    launcher.chmod(0o755)
    listing = subprocess.run([str(launcher), 'i'], capture_output=True, text=True).stdout
    if not re.search(r'\b7z\b', listing) or 'LZMA2' not in listing:
        raise SystemExit('the bundled 7-Zip cannot read .7z archives:\n' + listing[-800:])
    if Path('/usr/share/doc/7zip/copyright').is_file():
        (root / 'player/LICENSES').mkdir(parents=True, exist_ok=True)
        shutil.copyfile('/usr/share/doc/7zip/copyright', root / 'player/LICENSES/7zip-copyright.txt')


MAX_GLIBC = (2, 35)  # Ubuntu 22.04: build the player and this package there, so it runs on that glibc and newer


def check_glibc(root):
    """Stop if any program or library in the AppDir needs a glibc newer than MAX_GLIBC (built on too new a system)."""
    too_new = []
    for path in sorted(root.rglob('*')):
        if not path.is_file() or path.is_symlink():
            continue
        with path.open('rb') as f:
            if f.read(4) != b'\x7fELF':
                continue
        info = subprocess.run(['readelf', '--version-info', '-W', str(path)], capture_output=True, text=True).stdout
        need = max((tuple(map(int, v)) for v in re.findall(r'GLIBC_(\d+)\.(\d+)', info)), default=(0, 0))
        if need > MAX_GLIBC:
            too_new.append(f'  glibc {need[0]}.{need[1]}: {path.relative_to(root)}')
    if too_new:
        raise SystemExit(f'needs a glibc newer than {MAX_GLIBC[0]}.{MAX_GLIBC[1]} (build on Ubuntu 22.04):\n'
                         + '\n'.join(too_new))


def unix_text(root):
    """Our text files with Linux line endings, however this checkout has them."""
    for path in root.rglob('*'):
        if path.suffix in ('.py', '.sh', '.txt', '.md', '.json', '.h', '.glsl', '.vert', '.frag') and path.is_file():
            data = path.read_bytes()
            if b'\r\n' in data:
                path.write_bytes(data.replace(b'\r\n', b'\n'))


def package_appimage(root, output, version, tool, runtime, project, sevenzip):
    shutil.copyfile(project / 'native/installer/linux/appimage.py', root / 'appimage.py')
    bundle_python(root)
    bundle_7zip(root, sevenzip)
    app_run = root / 'AppRun'
    app_run.write_text('''#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ -n "${APPIMAGE:-}" ]; then
  HITZ_SETUP_DIR=$(dirname -- "$APPIMAGE")
  export HITZ_SETUP_DIR
fi
# Everything Setup, Settings and the game need is inside: Python with Tk, 7-Zip and the player's libraries.
PATH="$root/python/bin:$root/tools/bin:$PATH"
export PATH
exec "$root/python/bin/python3" "$root/appimage.py" "$@"
''')
    app_run.chmod(0o755)
    (root / 'nhl-hitz-2003.desktop').write_text(
        '[Desktop Entry]\nType=Application\nName=NHL Hitz 20-03\n'
        'Comment=Play NHL Hitz 20-03\nExec=AppRun\nIcon=nhl-hitz-2003\n'
        'Terminal=false\nCategories=Game;SportsGame;\n')
    shutil.copyfile(root / 'icon.png', root / 'nhl-hitz-2003.png')
    # RecompLauncher reads the manifest from the root of the AppImage, which it unpacks and runs as a plain folder.
    manifest_text = json.dumps(manifest('linux'), indent=2) + '\n'
    (root / 'recomplauncher.json').write_text(manifest_text)
    unix_text(root)
    check_glibc(root)
    artifact = output / f'NHLHitz2003-{version}-Linux-x64.AppImage'
    subprocess.run([str(tool), '--runtime-file', str(runtime), '--no-appstream', str(root), str(artifact)],
                   env=dict(os.environ, ARCH='x86_64', APPIMAGE_EXTRACT_AND_RUN='1'), check=True)
    # The same AppImage and manifest as an archive, for launchers that take that instead.
    sdk_manifest = root.parent / 'recomplauncher.json'
    sdk_manifest.write_text(manifest_text)
    archive = output / f'NHLHitz2003-{version}-Linux-x64.tar.gz'
    with tarfile.open(archive, 'w:gz') as tar:
        tar.add(artifact, arcname='NHLHitz2003.AppImage')
        tar.add(sdk_manifest, arcname=sdk_manifest.name)
    print(archive, archive.stat().st_size, hashlib.sha256(archive.read_bytes()).hexdigest())
    return artifact


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--source', type=Path, required=True)
    ap.add_argument('--project', type=Path, required=True)
    ap.add_argument('--output', type=Path, required=True)
    ap.add_argument('--version', default='1.0.5-linux')
    ap.add_argument('--sdl3-lib', type=Path, help='libSDL3.so.0 to ship beside the player (required when the player is built on SDL3)')
    ap.add_argument('--sevenzip', type=Path, default=Path('/usr/lib/7zip'), help='the folder with 7z and 7z.so')
    ap.add_argument('--appimagetool', type=Path)
    ap.add_argument('--appimage-runtime', type=Path)
    args = ap.parse_args()
    source, project, output = args.source.resolve(), args.project.resolve(), args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    version, commit = args.version, '7b923cc10900b278e60b906c7094622177ae9220'
    if not re.fullmatch(r'[0-9A-Za-z.-]+', version):
        ap.error('Invalid version label')
    if bool(args.appimagetool) != bool(args.appimage_runtime):
        ap.error('Provide both --appimagetool and --appimage-runtime for an AppImage build')
    with tempfile.TemporaryDirectory(prefix='hitz-linux-package-') as temp:
        root = Path(temp) / 'AppDir'
        root.mkdir(mode=0o755)
        for name in ('installer.py', 'disc.py'):
            shutil.copyfile(project / 'native/installer/linux-demo' / name, root / name)
        shutil.copyfile(project / 'native/installer/linux/production.py', root / 'production.py')
        shutil.copyfile(project / 'native/installer/linux/menu_shortcuts.py', root / 'menu_shortcuts.py')
        icon = project / 'native/resources/nhl_hitz_2003.png'
        shutil.copyfile(icon, root / 'icon.png')
        shutil.copyfile(project / 'native/ui/art/linux_side.png', root / 'linux_side.png')   # Setup's sidebar art
        header = (source / 'native/installer/manifest.h').read_text()
        files = {json.loads(name): int(size) for name, size in re.findall(r'\{ ("[^"]+"), (\d+)ULL \}', header)}
        xbe_hash = bytes(map(int, re.search(r'XBE_SHA256\[32\] = \{([^}]+)', header)[1].split(','))).hex()
        (root / 'supported-disc.json').write_text(json.dumps(dict(files=files, xbe_sha256=xbe_hash)))
        texture = dict(url='https://github.com/dalves408/nhlhitz2003recomp/releases/download/texture-pack-v1.0.1/texture.bin',
            bytes=1846593844, sha256='39ade92c2439c82e4294d3cb4ee004f30e94b2642aee6e5ad4d0b2bed177173b',
            extracted_bytes=2946748651, files=6198,
            manifest_sha256='f1e964e87d76b11af967e7289b87e203cf9fa592485b02c04e8b0a6318185d1b')
        metadata = dict(version=version, source_commit=commit, toolkit_commit='f0f8a461496a4f23d9b0aeaa284b8d70ba7ab82b',
            platform='Linux x86-64', texture=texture,
            packaging_patch='HITZ_SHADER_DIR=src/shaders (relative to launcher working directory)',
            game_files=len(files), game_bytes=sum(files.values()))
        (root / 'release.json').write_text(json.dumps(metadata, indent=2))
        (root / 'setup.py').write_text('''from pathlib import Path
import argparse
from installer import gui
from production import ProductionBackend
p = argparse.ArgumentParser()
p.add_argument('--install', type=Path, help='Noninteractive test installation')
p.add_argument('--source', type=Path)
p.add_argument('--no-textures', action='store_true')
p.add_argument('--no-shortcuts', action='store_true')
a = p.parse_args()
try:
    b = ProductionBackend()
except ValueError as exc:
    if not a.install:
        try:
            from tkinter import messagebox
            messagebox.showerror('Run Setup as your desktop user', str(exc))
        except Exception:
            pass
    p.error(str(exc))
if a.install:
    try:
        b.install(a.install, not a.no_textures, not a.no_shortcuts, lambda n, s: print(f'{n:.0f}% {s}', flush=True), a.source)
    except (OSError, ValueError) as exc:
        p.exit(1, str(exc) + '\\n')
    if b.downloaded: print('Noninteractive mode keeps the verified texture download:', b.downloaded)
else: gui(b)
''')
        player = root / 'player'
        binary = player / 'native/build-linux/nhl_hitz_2003'
        binary.parent.mkdir(parents=True)
        shutil.copy2(source / 'native/build-linux/nhl_hitz_2003_recomp', binary)
        subprocess.run(['strip', '--strip-debug', str(binary)], check=True)
        needed = subprocess.check_output(['readelf', '-d', str(binary)], text=True)
        if 'libSDL3.so' in needed:
            if not args.sdl3_lib or not args.sdl3_lib.is_file():
                raise SystemExit('the player is built on SDL3: pass --sdl3-lib path/to/libSDL3.so.0')
            shutil.copy2(args.sdl3_lib, binary.parent / 'libSDL3.so.0')
            metadata['sdl3_sha256'] = hashlib.sha256(args.sdl3_lib.read_bytes()).hexdigest()
        elif 'libSDL2' in needed:
            metadata['sdl2'] = 'system library'
        # libepoxy, libpng and libcrypto ship beside the player too (RUNPATH $ORIGIN), so only the GPU driver comes
        # from the system.
        out = subprocess.check_output(['ldd', str(source / 'native/build-linux/nhl_hitz_2003_recomp')], text=True)
        for name, target in re.findall(r'^\s*(libepoxy\.so\.\d+|libpng16\.so\.\d+|libcrypto\.so\.\d+) => (/\S+)', out, re.M):
            shutil.copy2(Path(target).resolve(), binary.parent / name)
        if 'libepoxy' in needed and not (binary.parent / 'libepoxy.so.0').is_file():
            raise SystemExit('libepoxy.so.0 not found on the build machine')
        binary.chmod(0o755)
        metadata['player_sha256'] = hashlib.sha256(binary.read_bytes()).hexdigest()
        versions = re.findall(r'GLIBC_(\d+)\.(\d+)', subprocess.check_output(['readelf', '--version-info', str(binary)], text=True))
        metadata['elf_glibc_required'] = '.'.join(map(str, max(tuple(map(int, value)) for value in versions)))
        generated = source / 'native/src/recomp/gen'
        generated_hash = hashlib.sha256()
        for path in sorted(generated.glob('*')):
            if path.is_file():
                generated_hash.update(path.name.encode() + b'\0' + hashlib.sha256(path.read_bytes()).digest())
        metadata['generated_sources_sha256'] = generated_hash.hexdigest()
        (root / 'release.json').write_text(json.dumps(metadata, indent=2))
        shutil.copytree(source / 'native/src/shaders', player / 'native/src/shaders')
        (player / 'native/ui/art').mkdir(parents=True)          # the overlays' pictures (scripts/make_ui_art.py)
        for name in ('back.png', 'wordmark.png', 'puck.png'):
            shutil.copyfile(source / 'native/ui/art' / name, player / 'native/ui/art' / name)
        shutil.copytree(source / 'native/ui/art/prompts', player / 'native/ui/art/prompts')     # scripts/make_prompts.py
        shutil.copytree(source / 'native/borders', player / 'native/borders')                   # scripts/make_borders.py
        shutil.copyfile(source / 'linux/nhl_config.py', player / 'nhl_config.py')
        shutil.copyfile(icon, player / 'icon.png')
        shutil.copyfile(project / 'native/installer/linux/menu_shortcuts.py', player / 'menu_shortcuts.py')
        (player / 'install-shortcuts.py').write_text('#!/usr/bin/env python3\nfrom menu_shortcuts import main\nmain()\n')
        (player / 'play.sh').write_text(PLAY.replace('@VERSION@', args.version))
        (player / 'settings.sh').write_text('#!/bin/sh\nROOT=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)\nexec python3 "$ROOT/nhl_config.py"\n')
        for name in ('play.sh', 'settings.sh', 'install-shortcuts.py'):
            (player / name).chmod(0o755)
        for base, name in [(source, 'LICENSE'), (source / 'tools/xboxrecomp', 'LICENSE')]:
            if (base / name).is_file():
                target = player / ('LICENSE-toolkit.txt' if base.name == 'xboxrecomp' else 'LICENSE.txt')
                shutil.copyfile(base / name, target)
        toolkit = source / 'tools/xboxrecomp'
        if (toolkit / 'NOTICE').is_file():
            shutil.copyfile(toolkit / 'NOTICE', player / 'NOTICE-toolkit.txt')
        if (toolkit / 'LICENSES').is_dir():
            shutil.copytree(toolkit / 'LICENSES', player / 'LICENSES')
        sdl3_license = project / 'native/third_party/SDL3-3.4.20/LICENSE.txt'
        if (binary.parent / 'libSDL3.so.0').is_file() and sdl3_license.is_file():
            (player / 'LICENSES').mkdir(exist_ok=True)
            shutil.copyfile(sdl3_license, player / 'LICENSES' / 'SDL3-LICENSE.txt')
        smaa_license = project / 'native/src/smaa/LICENSE.txt'      # its shader and tables are built in
        (player / 'LICENSES').mkdir(exist_ok=True)
        shutil.copyfile(smaa_license, player / 'LICENSES' / 'SMAA-LICENSE.txt')
        shutil.copyfile(project / 'native/third_party/core-math/LICENSE', player / 'LICENSES' / 'CORE-MATH-LICENSE.txt')   # built in too
        if (source / 'native/third_party/xxhash.h').is_file():
            licenses = player / 'LICENSES'
            licenses.mkdir(exist_ok=True)
            shutil.copyfile(source / 'native/third_party/xxhash.h', licenses / 'xxhash.h')
        (player / 'README-LINUX.txt').write_text(f'''NHL Hitz 20-03 — Linux test build
Install: sh NHLHitz2003-Setup-{version}-x86_64.run
Choose a new or existing NHL Hitz 20-03 installation folder. Setup reuses valid
game_files and keeps existing texture_pack contents. Provide an Xbox USA
ISO/XISO or extracted game folder if valid game data is missing.
Optional hi-res: place the existing shared texture.bin beside Setup to avoid
downloading it. Otherwise Setup downloads it with resume support.

To play, open the AppImage in the install folder (or use the menu entry); --settings opens the settings.
F1 opens in-game settings.
Requires x86-64 Linux with glibc 2.35 or newer (Ubuntu 22.04, Debian 12, Fedora 36 and later) and an OpenGL 3.3 driver. Nothing else needs installing:
SDL3, libepoxy, libpng, Python with Tk (for Setup and Settings) and 7-Zip (for the texture pack) are included.
Controllers: Xbox, PlayStation, Switch and most other pads work (SDL3). If Steam is running with Steam Input
on, it can take the pad away from the game: turn Steam Input off for that controller, or close Steam.
Hold Back (Share) and press Start (Options) on a pad to open the in-game settings, like F1.
Hi-res DDS formats may require additional GPU capabilities.
Portable: everything the game writes (saves, settings, keymap, logs, caches, the download cache) is in the
"data" folder inside the install folder. Copy or delete the install folder as one piece. Files that
older versions kept in ~/.local/share/nhlhitz2003 are moved there on the first start (the newer copy of a
file wins; an older duplicate goes to data/old-folder-backup).
Log: data/logs/play.log (earlier launches: play-<date>.log beside it). Shader prewarm: data/cache.
Default fresh settings: 1x, fullscreen, 4:3, 60 FPS, enhancements off.
Enable hi-res in settings.sh or F1 with render scale 2x or greater.
There is no uninstaller: delete the install folder to remove the game. If you made menu entries, delete the
two NHL Hitz 20-03 .desktop files in ~/.local/share/applications and ~/.local/share/icons/nhl-hitz-2003.png.
Setup can update or repair an existing installation in place.
Menu repair (no reinstall): run the AppImage with --setup.
Run Setup as your normal desktop user, without sudo.
''')
        if args.appimagetool:
            readme = player / 'README-LINUX.txt'
            readme.write_text(readme.read_text().replace(
                f'Install: sh NHLHitz2003-Setup-{version}-x86_64.run',
                f'Run: chmod +x NHLHitz2003-{version}-Linux-x64.AppImage\n'
                f'     ./NHLHitz2003-{version}-Linux-x64.AppImage\n'
                'Opened from an installed game folder it plays; anywhere else it opens Setup.\n'
                'Use --setup to repair or update an installation.\n'
                'RecompLauncher installs, updates and starts this AppImage by itself.'))
            artifact = package_appimage(root, output, version, args.appimagetool.resolve(),
                                        args.appimage_runtime.resolve(), project, args.sevenzip.resolve())
        else:
            artifact = output / f'NHLHitz2003-Setup-{version}-x86_64.run'
            with artifact.open('wb') as target:
                target.write(LAUNCHER.encode())
                with tarfile.open(fileobj=target, mode='w:gz') as tar:
                    for path in sorted(root.iterdir()):
                        tar.add(path, arcname=path.name)
        # The output is only the release files: the AppImage and the tar.gz (or the .run without appimagetool).
        print(artifact, artifact.stat().st_size, hashlib.sha256(artifact.read_bytes()).hexdigest())

if __name__ == '__main__':
    main()
