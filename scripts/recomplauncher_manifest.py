"""Generate the RecompLauncher manifest for a platform release.

The rules: https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md . What the game writes goes to
{data} (<install>/recompdata, RECOMPLAUNCHER_DATA). On Linux the launcher unpacks the AppImage and starts its AppRun,
so the game files go to {data} as well; on Windows they stay in <install>/game_files, where earlier versions put them.
The setup step runs again after every update and must then finish without the player's disc image (keeps_copy)."""
from pathlib import Path


def borders():
    """The names of the pictures in native/borders."""
    return sorted(path.stem for path in (Path(__file__).resolve().parent.parent / 'native/borders').glob('*.png'))


def manifest(platform):
    linux = platform == 'linux'
    data = '{data}'
    game_files = data + '/game_files' if linux else '{install}/game_files'

    def setting(identifier, label, key, choices, default, help_text=None):
        row = {
            'id': identifier, 'label': label,
            'choices': [{'label': name, 'set': {key: str(value)}} for name, value in choices],
            'defaults': {key: str(default)},
        }
        if help_text:
            row['help'] = help_text
        return row

    toggle = [('Off', 0), ('On', 1)]
    settings = [
        setting('scale', 'Render scale', 'display/resolution_scale',
                [(f'{n}x', n) for n in range(1, 6)], 1),
        setting('fullscreen', 'Fullscreen', 'display/fullscreen', toggle, 1),
        setting('picture', 'Picture', 'display/picture',
                [('4:3 (original)', 0), ('3:2', 6), ('16:10', 3), ('16:9', 1), ('21:9', 4), ('Whole screen', 5),
                 ('Stretched 4:3', 2)], 0,
                'A picture wider than 4:3 shows more of the rink to the left and right. A border fills what it leaves free.'),
        setting('border', 'Border', 'display/border',
                [(name, name) for name in ['Off'] + borders()], borders()[0],
                'Your own pictures: see borders/README.txt. They are chosen in the game (F1).'),
        setting('prompts', 'Button icons', 'display/prompts',
                [(name, n) for n, name in enumerate(('Auto', 'Keyboard', 'Xbox (original)', 'Xbox 360', 'Xbox One / Series',
                                                     'PlayStation 4', 'PlayStation 5', 'Switch Pro', 'Switch Joy-Con'))], 0,
                'Auto follows the controller or keyboard you use.'),
        setting('vsync', 'VSync', 'display/vsync', toggle, 1,
                'On by default: it keeps a fast camera pan smooth. Turn it off to measure frame rates.'),
        setting('frame-cap', 'Frame cap', 'display/frame_rate',
                [(f'{n} FPS', n) for n in (30, 60, 120, 144, 240)] + [('Unlimited', 0)], 60),
        setting('smaa', 'SMAA Ultra', 'display/smaa', toggle, 0,
                'Smooths jagged edges after the picture is drawn (SMAA, Ultra quality).'),
        setting('sharpen', 'Sharpening', 'display/sharpen',
                [('Off', 0), ('Low', 1), ('Medium', 2), ('High', 3)], 0),
        setting('anisotropy', 'Anisotropic filtering', 'display/anisotropy',
                [('Off', 1)] + [(f'{n}x', n) for n in (2, 4, 8, 16)], 1),
        setting('skip-intros', 'Skip intro movies', 'extras/skip_intros', toggle, 0),
        setting('textures', 'Hi-res textures', 'textures/enabled', toggle, 0),
    ]
    settings[-1]['help'] = 'Requires the texture pack and a render scale of 2x or higher.'
    return {
        '$schema': 'https://recomplauncher.com/schema/recomplauncher.json',
        'format': 1,
        'name': 'NHL Hitz 20-03',
        'repo': 'dalves408/nhlhitz2003recomp',
        'inputs': [{'id': 'game', 'role': 'game',
                    'label': 'Your NHL Hitz 20-03 Xbox disc image (.iso, USA) or the extracted game folder',
                    'help': 'Only the USA version works. A folder is the one that holds default.xbe.',
                    'formats': [{'type': 'file'}, {'type': 'folder'}],
                    'check': {'file': 'default.xbe', 'xdvdfs': 'default.xbe'}}],
        'start': {'program': ['NHLHitz2003.AppImage' if linux else 'nhl_hitz_2003.exe'],
                  'args': ['--play'] if linux else [], 'opens': 'game'},
        'prepare': {'program': ['NHLHitz2003.AppImage' if linux else 'nhl_hitz_2003.exe'],
                    'args': ['--prepare', '--game={input:game}'] + ([] if linux else [game_files]),
                    'label': 'Verify and import NHL Hitz 20-03 game files',
                    'done': [game_files + '/default.xbe'], 'keeps_copy': True},
        'config': [{'format': 'ini', 'file': [{'path': data + '/settings.ini'}],
                    'new': {key: value for option in settings for key, value in option['defaults'].items()}}],
        'settings': settings,
        'saves': [data + '/SaveData'],
        'android_saves_shared': True,      # the Android app's save door (native/android) offers the same one folder
        'folders': {'game': [{'path': game_files}], 'logs': [{'path': data + '/logs'}]},
        'system': {'linux': {'glibc': '2.35', 'graphics': {'opengl': '3.3'}},
                   'windows': {'version': '10', 'graphics': {'d3d11': '11'}},
                   # as the README says
                   'minimum': {'cpu': '64-bit (x86-64)', 'storage': 'About 2 GB, and about 3 GB more for the hi-res textures'}},
        'actions': [{'id': 'logs', 'label': 'Open Logs Folder', 'open': 'logs'}],
        'looks': {'graphics': 'opengl' if linux else 'd3d11', 'lines': 480},
    }
