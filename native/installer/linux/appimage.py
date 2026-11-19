"""Standalone and RecompLauncher entry points for the Linux AppImage."""
import argparse
from contextlib import contextmanager
import fcntl
import os
from pathlib import Path
import shutil
import tempfile

from installer import gui
from production import ProductionBackend, ROOT, data_home, data_folder, ensure_settings


def launcher_data_folder():
    """Inside a RecompLauncher install (recomplauncher.json beside the AppImage) saves and settings live in that
    folder's data/, which is where the launcher's manifest points ({install}/data). The game files stay where the
    prepare step put them (the default or recorded game folder), so an update through the launcher needs no
    re-import. Anywhere else this is None and the data folder is <game folder>/data."""
    image = os.environ.get('APPIMAGE')
    if image and (Path(image).parent / 'recomplauncher.json').is_file():
        return Path(image).parent / 'data'
    return None

IMAGE_NAME = 'NHLHitz2003.AppImage'


class AppImageBackend(ProductionBackend):
    def __init__(self):
        super().__init__()
        # Nothing is kept outside the install folder, except one small note beside the AppImage that says
        # which folder it was installed to (older versions kept it in ~/.local/share/nhlhitz2003).
        image = os.environ.get('APPIMAGE')
        self.legacy_location = data_home() / 'nhlhitz2003' / 'appimage-game-folder'
        self.location = (Path(image).parent / '.nhlhitz2003-folder') if image else self.legacy_location
        for note in (self.location, self.legacy_location):
            if note.is_file():
                folder = Path(note.read_text().rstrip('\n'))
                if folder.is_absolute():
                    self.default_folder = folder
                    break
        self.data = Path(os.environ.get('XDG_RUNTIME_DIR') or tempfile.gettempdir())   # only for the setup lock

    @contextmanager
    def setup_lock(self):
        self.data.mkdir(parents=True, exist_ok=True)
        with (self.data / 'nhlhitz2003-setup.lock').open('a') as lock:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError as exc:
                raise ValueError('Another NHL Hitz 20-03 setup is already running.') from exc
            yield

    def stage_program(self, stage):
        image = os.environ.get('APPIMAGE')
        if not image or not Path(image).is_file():
            raise ValueError('Open the AppImage file itself to install the desktop launchers.')
        shutil.copy2(image, stage / IMAGE_NAME)
        (stage / IMAGE_NAME).chmod(0o755)
        for name in ('icon.png', 'README-LINUX.txt'):        # menu entries are repaired with --setup
            shutil.copy2(ROOT / 'player' / name, stage / name)
        for script, option in (('play.sh', '--play'), ('settings.sh', '--settings')):
            launcher = stage / script
            launcher.write_text(
                '#!/bin/sh\nset -eu\n'
                'dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)\n'
                'if [ ! -c /dev/fuse ]; then export APPIMAGE_EXTRACT_AND_RUN=1; fi\n'
                f'exec "$dir/{IMAGE_NAME}" {option} --data-dir "$dir" "$@"\n')
            launcher.chmod(0o755)

    def install(self, destination, textures, shortcut, report, source):
        with self.setup_lock():
            dest = super().install(destination, textures, shortcut, report, source)
            for note in (self.location, self.legacy_location):
                try:
                    note.parent.mkdir(parents=True, exist_ok=True)
                    with tempfile.NamedTemporaryFile(mode='w', encoding='utf-8', dir=note.parent, delete=False) as stream:
                        pending = Path(stream.name)
                        stream.write(str(dest) + '\n')
                    try:
                        pending.replace(note)
                    finally:
                        pending.unlink(missing_ok=True)
                    break                       # the first place that can be written is enough
                except OSError:
                    continue
            return dest

    def prepare(self, destination, source, textures):
        def report(percent, message):
            print(f'progress {percent / 100:.4f} {" ".join(message.splitlines())}', flush=True)
        with self.setup_lock():
            existing = self.installed_game(destination)
            if source and existing and source.resolve() != existing.resolve():
                self.validate(source, lambda message: report(0, message))
            super().install(destination, textures, False, report, source, install_program=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--setup', action='store_true', help='Open the standalone setup wizard')
    mode.add_argument('--prepare', action='store_true', help='Import game data without a window')
    mode.add_argument('--play', action='store_true', help='Play directly without opening Setup')
    mode.add_argument('--settings', action='store_true', help='Open the game settings')
    parser.add_argument('--game', type=Path, help='Xbox USA disc image or extracted source for --prepare')
    parser.add_argument('--data-dir', type=Path, help='Directory holding game_files and texture_pack')
    parser.add_argument('--textures', action='store_true', help='Also install hi-res textures in --prepare mode')
    args, extra = parser.parse_known_args()
    if (args.game or args.textures) and not args.prepare:
        parser.error('--game and --textures require --prepare')
    if extra and not args.play:
        parser.error('unrecognized arguments: ' + ' '.join(extra))
    try:
        backend = AppImageBackend()
        destination = (args.data_dir or backend.default_folder).expanduser().resolve()
        data = launcher_data_folder() or data_folder(destination)   # saves, settings, logs: in the install folder
        os.environ['NHLHITZ2003_DATA'] = str(data)
        if args.prepare:
            backend.prepare(destination, args.game, args.textures)
            return
        if args.settings:
            ensure_settings(destination, data)
            os.environ['XDG_DATA_HOME'] = str(data_home())
            os.execv(str(ROOT / 'player/settings.sh'), ['settings.sh'])
        source = backend.installed_game(destination)
        if not args.setup and source:
            try:
                backend.validate(source, lambda _: None)
            except (OSError, ValueError):
                if args.play:
                    raise
            else:
                ensure_settings(destination, data)
                os.environ['XDG_DATA_HOME'] = str(data_home())
                os.environ['HITZ_GAME_ROOT'] = str(destination)
                script = ROOT / 'player/play.sh'
                os.execv(str(script), [str(script), *extra])
        if args.play:
            raise ValueError('No valid game data. Run Setup with your Xbox USA disc image or extracted folder.')
        backend.default_folder = destination
        gui(backend)
    except (OSError, ValueError) as exc:
        parser.exit(1, str(exc) + '\n')


if __name__ == '__main__':
    main()
