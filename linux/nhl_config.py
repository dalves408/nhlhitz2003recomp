#!/usr/bin/env python3
"""NHL Hitz 20-03 - Settings (Linux port of native/config/config.c).
Reads and writes the same settings.ini the Linux game uses:
<install folder>/data/settings.ini (NHLHITZ2003_DATA; older versions used ~/.local/share/nhlhitz2003),
sections [display], [textures] and [extras], and keymap.ini beside it ([keys], Windows virtual-key codes,
the same file config.exe writes; overrides/keyboard.c reads it). play.sh leaves these to the game,
which reads them at start-up."""
import os, configparser, tkinter as tk
from tkinter import ttk

def ini_path(name="settings.ini"):
    # the portable data folder (<install folder>/data) when the launcher set it, else the old place
    portable = os.environ.get("NHLHITZ2003_DATA")
    if portable:
        return os.path.join(portable, name)
    base = os.environ.get("XDG_DATA_HOME") or os.path.join(os.path.expanduser("~"), ".local", "share")
    return os.path.join(base, "nhlhitz2003", name)

# Controls: native/overrides/nhl_keymap.h (id, label, key, alternate key), Windows VK codes, 0 = none.
KEYMAP = [
    ("dpad_up", "D-pad up", 0x26, 0), ("dpad_down", "D-pad down", 0x28, 0),
    ("dpad_left", "D-pad left", 0x25, 0), ("dpad_right", "D-pad right", 0x27, 0),
    ("start", "Start", 0x0D, 0), ("back", "Back", 0x08, 0),
    ("lthumb", "Left stick click", 0x10, 0), ("rthumb", "Right stick click", 0x11, 0),
    ("a", "A", ord("Z"), 0), ("b", "B", ord("X"), 0), ("x", "X", ord("C"), 0), ("y", "Y", ord("V"), 0),
    ("white", "White", ord("Q"), 0), ("black", "Black", ord("E"), 0),
    ("ltrigger", "Left trigger", ord("1"), 0), ("rtrigger", "Right trigger", ord("3"), 0),
    ("lstick_up", "Left stick up", ord("W"), 0x68), ("lstick_down", "Left stick down", ord("S"), 0x62),
    ("lstick_left", "Left stick left", ord("A"), 0x64), ("lstick_right", "Left stick right", ord("D"), 0x66),
    ("rstick_up", "Right stick up", ord("I"), 0), ("rstick_down", "Right stick down", ord("K"), 0),
    ("rstick_left", "Right stick left", ord("J"), 0), ("rstick_right", "Right stick right", ord("L"), 0),
]
# Tk keysym -> the VK the game sees for that key. Mirrors xbox_InputSdlKeyToVk (keyboard_sdl.c):
# SDL keycodes follow the layout like Tk keysyms do, and Shift/Ctrl/Alt are one VK for either side.
_VK = {"Return": 0x0D, "KP_Enter": 0x0D, "BackSpace": 0x08, "Shift_L": 0x10, "Shift_R": 0x10,
       "Control_L": 0x11, "Control_R": 0x11, "Alt_L": 0x12, "Alt_R": 0x12, "ISO_Level3_Shift": 0x12,
       "Meta_L": 0x12, "Meta_R": 0x12, "Super_L": 0x5B, "Super_R": 0x5C,
       "Up": 0x26, "Down": 0x28, "Left": 0x25, "Right": 0x27, "Tab": 0x09, "ISO_Left_Tab": 0x09,
       "Escape": 0x1B, "space": 0x20, "Pause": 0x13, "Caps_Lock": 0x14, "Prior": 0x21, "Next": 0x22,
       "End": 0x23, "Home": 0x24, "Insert": 0x2D, "Delete": 0x2E,
       "KP_Multiply": 0x6A, "KP_Add": 0x6B, "KP_Subtract": 0x6D, "KP_Decimal": 0x6E, "KP_Delete": 0x6E,
       "KP_Separator": 0x6E, "KP_Divide": 0x6F,
       "semicolon": 0xBA, "colon": 0xBA, "equal": 0xBB, "plus": 0xBB, "comma": 0xBC, "less": 0xBC,
       "minus": 0xBD, "underscore": 0xBD, "period": 0xBE, "greater": 0xBE, "slash": 0xBF, "question": 0xBF,
       "grave": 0xC0, "asciitilde": 0xC0, "bracketleft": 0xDB, "braceleft": 0xDB, "backslash": 0xDC, "bar": 0xDC,
       "bracketright": 0xDD, "braceright": 0xDD, "apostrophe": 0xDE, "quotedbl": 0xDE,
       "exclam": 0x31, "at": 0x32, "numbersign": 0x33, "dollar": 0x34, "percent": 0x35,
       "asciicircum": 0x36, "ampersand": 0x37, "asterisk": 0x38, "parenleft": 0x39, "parenright": 0x30}
# SDL gives the keypad's digit keycodes whatever Num Lock says; Tk gives the navigation names when it is off.
for _i, _n in enumerate(["Insert", "End", "Down", "Next", "Left", "Begin", "Right", "Home", "Up", "Prior"]):
    _VK["KP_%d" % _i] = 0x60 + _i; _VK["KP_" + _n] = 0x60 + _i
for _i in range(1, 13): _VK["F%d" % _i] = 0x6F + _i

def keysym_vk(sym):
    if len(sym) == 1 and sym.isascii() and sym.isalnum(): return ord(sym.upper())
    return _VK.get(sym, 0)

_NAMES = {0x0D: "Enter", 0x08: "Backspace", 0x10: "Shift", 0x11: "Ctrl", 0x12: "Alt", 0x26: "Up", 0x28: "Down",
          0x25: "Left", 0x27: "Right", 0x09: "Tab", 0x1B: "Esc", 0x20: "Space", 0x13: "Pause", 0x14: "Caps Lock",
          0x21: "Page Up", 0x22: "Page Down", 0x23: "End", 0x24: "Home", 0x2D: "Insert", 0x2E: "Delete",
          0x6A: "Num *", 0x6B: "Num +", 0x6D: "Num -", 0x6E: "Num Del", 0x6F: "Num /", 0xBA: ";", 0xBB: "=",
          0xBC: ",", 0xBD: "-", 0xBE: ".", 0xBF: "/", 0xC0: "`", 0xDB: "[", 0xDC: "\\", 0xDD: "]", 0xDE: "'",
          0x5B: "Left Windows", 0x5C: "Right Windows"}

def key_name(vk):
    if not vk: return "(none)"
    if vk in _NAMES: return _NAMES[vk]
    if 0x30 <= vk <= 0x39 or 0x41 <= vk <= 0x5A: return chr(vk)
    if 0x60 <= vk <= 0x69: return "Num %d" % (vk - 0x60)
    if 0x70 <= vk <= 0x7B: return "F%d" % (vk - 0x6F)
    return "Key %d" % vk

T_RES = ["1x  640x480 (Native)", "2x  1280x960", "3x  1920x1440", "4x  2560x1920", "5x  3200x2400"]
T_OFFON = ["Off", "On"]
T_PICTURE = ["4:3 (original)", "3:2", "16:10", "16:9", "21:9", "Whole screen", "Stretched 4:3"]; T_SHARP = ["Off", "Low", "Medium", "High"]
T_FPS = ["30", "60 (original)", "120", "144", "240", "Uncapped"]
T_ANISO = ["Off", "2x", "4x", "8x", "16x"]
V_RES = [1, 2, 3, 4, 5]; V_OFFON = [0, 1]; V_FPS = [30, 60, 120, 144, 240, 0]; V_ANISO = [1, 2, 4, 8, 16]; V_PICTURE = [0, 6, 3, 1, 4, 5, 2]; V_SHARP = [0, 1, 2, 3]
T_PROMPTS = ["Auto", "Keyboard", "Xbox (original)", "Xbox 360", "Xbox One / Series", "PlayStation 4", "PlayStation 5",
             "Switch Pro", "Switch Joy-Con"]

def border_names():
    """Off, and the pictures in the game's borders folder and the player's own, as native/src/borders.c lists them."""
    here = os.path.dirname(os.path.abspath(__file__)); names = {}
    for d in (os.path.join(here, "native", "borders"), os.path.join(here, "..", "native", "borders"),
              os.path.join(os.path.dirname(ini_path()), "borders")):
        try: files = os.listdir(d)
        except OSError: continue
        for f in files:
            if f.lower().endswith(".png") and len(f) > 4 and not f.startswith("."): names[f[:-4].lower()] = f[:-4]
    return ["Off"] + [names[k] for k in sorted(names)]

T_BORDER = border_names()
# label, key, texts, values, default index, available on Linux
VIDEO = [
    ("Render Scale", "resolution_scale", T_RES, V_RES, 0, True),
    ("Fullscreen", "fullscreen", T_OFFON, V_OFFON, 0, True),
    ("Picture", "picture", T_PICTURE, V_PICTURE, 0, True),
    ("Border", "border", T_BORDER, T_BORDER, min(1, len(T_BORDER) - 1), True),       # stored by name
    ("Button icons", "prompts", T_PROMPTS, list(range(9)), 0, True),
    ("VSync", "vsync", T_OFFON, V_OFFON, 0, True),
    ("Frame Rate", "frame_rate", T_FPS, V_FPS, 1, True),
    ("SMAA Ultra", "smaa", T_OFFON, V_OFFON, 0, True),
    ("Sharpening", "sharpen", T_SHARP, V_SHARP, 0, True),
    ("Anisotropic filter", "anisotropy", T_ANISO, V_ANISO, 0, True),
]
# label, key in [extras], choices (the value is the choice's place): native/src/extras_table.c
GAMES = "Game's own"; STYLES = [GAMES, "Style 1", "Style 2", "Style 3", "Style 4"]
EXTRAS = [
    ("Skip intro movies", "skip_intros", T_OFFON), ("Ice reflections", "reflections", [GAMES, "Stronger", "Mirror"]),
    ("Ice spray", "ice_spray", ["Normal", "More", "A lot"]), ("Players on the bench", "hide_bench", ["Shown", "Hidden"]),
    ("Big heads", "big_heads", [GAMES, "Big", "Huge"]), ("Unlimited turbo", "turbo", T_OFFON),
    ("Bulldozer puck", "bulldozer", T_OFFON), ("Fights", "fights", [GAMES, "None", "Up to 10 a game"]),
    ("Puck size", "puck_size", [GAMES, "Large", "Extra large", "Giant"]), ("Puck trail", "puck_effect", STYLES),
    ("Puck glow", "puck_glow", STYLES), ("Puck shadow", "puck_shadow", [GAMES, "Off", "On"]),
    ("Crowd", "empty_stands", [GAMES, "Empty stands"]),
]
TEX = [("enabled", "Use hi-res textures (Render Scale 2x or higher)", 0), ("rink", "Rink", 1), ("logos", "Logos", 1),
       ("jerseys", "Jerseys", 1), ("glow", "Glow", 1), ("other", "Other", 1)]

def nearest(values, v):
    if v is None: return None
    return min(range(len(values)), key=lambda i: abs(values[i] - v))

class App:
    def __init__(self, root):
        self.root = root
        root.title("NHL Hitz 20-03 - Settings"); root.geometry("600x690"); root.resizable(False, False)
        icon = os.path.expanduser("~/.local/share/icons/hicolor/64x64/apps/nhlhitz2003.png")
        if os.path.exists(icon):
            self._icon = tk.PhotoImage(file=icon); root.iconphoto(True, self._icon)
        self.style(root)
        self.header(root)
        Y = 100                                   # everything below the art header
        nb = ttk.Notebook(root); nb.place(x=10, y=10 + Y, width=580, height=500)
        vf = ttk.Frame(nb); nb.add(vf, text="Video")
        cf = ttk.Frame(nb); nb.add(cf, text="Controls")
        tf = ttk.Frame(nb); nb.add(tf, text="Textures")
        xf = ttk.Frame(nb); nb.add(xf, text="Extras")
        self.nb, self.cf = nb, cf
        ttk.Label(vf, text="Video options. These are the same as the game's F1 menu; set them here before you start the game.",
                  wraplength=540).place(x=20, y=14)
        self.combos = []
        for i, (label, key, texts, values, d, ok) in enumerate(VIDEO):
            y = 52 + i * 34
            ttk.Label(vf, text=label).place(x=30, y=y + 4)
            c = ttk.Combobox(vf, values=texts if ok else ["Not available on Linux"], state="readonly" if ok else "disabled", width=34)
            c.place(x=220, y=y); self.combos.append(c)
        ttk.Label(vf, text="Fullscreen starts the game in a borderless full-screen window. A Picture wider than 4:3 shows more "
                  "of the rink; a Border fills what it leaves of the screen. Button icons: Auto follows the controller or keyboard you use. Hi-res textures need Render Scale 2x or higher. Changes made in the game's F1 menu apply at once.",
                  wraplength=540).place(x=20, y=52 + len(VIDEO) * 34 + 4)
        ttk.Label(tf, text="Hi-res texture pack. Each kind can be switched off on its own.", wraplength=540).place(x=20, y=14)
        self.tex = []; self.texcb = []
        for i, (key, label, d) in enumerate(TEX):
            v = tk.IntVar(); cb = ttk.Checkbutton(tf, text=label, variable=v)
            cb.place(x=30 if i == 0 else 50, y=60 + i * 34); self.tex.append(v); self.texcb.append(cb)
        ttk.Label(xf, text="These are also in the game's F1 menu. The cheats are off in online games.",
                  wraplength=540).place(x=20, y=14)
        self.extras = []
        for i, (label, key, texts) in enumerate(EXTRAS):
            ttk.Label(xf, text=label).place(x=30, y=48 + i * 31)
            c = ttk.Combobox(xf, values=texts, state="readonly", width=34); c.place(x=220, y=44 + i * 31); self.extras.append(c)
        self.combos[0].bind("<<ComboboxSelected>>", lambda e: self.scale_changed(), add="+")
        # Controls tab, as config.exe's: the list, then Change key / Change alternate / Clear.
        self.keys = [[k0, k1] for (i, l, k0, k1) in KEYMAP]; self.wait = None
        tv = ttk.Treeview(cf, columns=("key", "alt"), show="tree headings", selectmode="browse", height=18)
        tv.heading("#0", text="Action", anchor="w"); tv.heading("key", text="Key", anchor="w")
        tv.heading("alt", text="Alternate key", anchor="w")
        tv.column("#0", width=210, stretch=False); tv.column("key", width=165, stretch=False); tv.column("alt", width=165, stretch=False)
        for n, (i, label, k0, k1) in enumerate(KEYMAP): tv.insert("", "end", iid=str(n), text=label)
        tv.place(x=10, y=10, width=556, height=400); tv.selection_set("0"); tv.focus("0")
        tv.bind("<Double-1>", lambda e: self.begin_wait(0)); self.tv = tv
        ttk.Button(cf, text="Change key", command=lambda: self.begin_wait(0)).place(x=10, y=420, width=100, height=28)
        ttk.Button(cf, text="Change alternate", command=lambda: self.begin_wait(1)).place(x=116, y=420, width=130, height=28)
        ttk.Button(cf, text="Clear", command=self.clear_key).place(x=252, y=420, width=70, height=28)
        root.bind_all("<KeyPress>", self.on_key, add="+")
        nb.bind("<<NotebookTabChanged>>", self.tab_changed)
        self.status = ttk.Label(root, text="", wraplength=580); self.status.place(x=10, y=514 + Y)
        ttk.Button(root, text="RESET DEFAULTS", command=self.reset).place(x=10, y=548 + Y, width=160, height=32)
        ttk.Button(root, text="SAVE", command=self.save).place(x=414, y=548 + Y, width=84, height=32)
        ttk.Button(root, text="CLOSE", command=root.destroy).place(x=506, y=548 + Y, width=84, height=32)
        self.load()

    # The look of the Windows settings app (ui/hitz_ui.c): the menus' deep blue, white heavy-italic type, yellow
    # for what is selected, gunmetal buttons that light up in the cover's fire, and the art in the header.
    BG, BAR, FIELD, TEXT, WHITE, DIM = "#0a1a3a", "#050c1c", "#080a0e", "#cedaec", "#f6f8fc", "#7688a6"
    ORANGE, YELLOW, STEEL, CHROME, METAL, SEL = "#ff7a00", "#ffd400", "#38609c", "#c6ccd6", "#2e333c", "#102a5c"

    def style(self, root):
        root.configure(bg=self.BG)
        s = ttk.Style(); s.theme_use("clam")
        s.configure(".", background=self.BG, foreground=self.TEXT, fieldbackground=self.FIELD, bordercolor=self.STEEL,
                    lightcolor=self.STEEL, darkcolor=self.BAR, troughcolor=self.FIELD, focuscolor=self.ORANGE,
                    selectbackground=self.SEL, selectforeground=self.YELLOW, insertcolor=self.WHITE)
        s.configure("TFrame", background=self.BG)
        s.configure("TLabel", background=self.BG, foreground=self.TEXT)
        s.configure("TNotebook", background=self.BG, bordercolor=self.STEEL, tabmargins=(2, 4, 2, 0))
        s.configure("TNotebook.Tab", background=self.METAL, foreground=self.TEXT, padding=(18, 6),
                    font=("DejaVu Sans", 10, "bold italic"), bordercolor=self.STEEL)
        s.map("TNotebook.Tab", background=[("selected", self.SEL)], foreground=[("selected", self.YELLOW)])
        s.configure("TButton", background=self.METAL, foreground=self.WHITE, bordercolor=self.CHROME,
                    font=("DejaVu Sans", 10, "bold italic"))
        s.map("TButton", background=[("pressed", "#d62218"), ("active", self.ORANGE)], foreground=[("active", "#0a0a0e")])
        s.configure("TCheckbutton", background=self.BG, foreground=self.WHITE, indicatorbackground=self.FIELD,
                    indicatorforeground=self.ORANGE)
        s.map("TCheckbutton", background=[("active", self.BG)], foreground=[("disabled", self.DIM), ("active", self.YELLOW)])
        s.configure("TCombobox", fieldbackground=self.FIELD, background=self.METAL, foreground=self.WHITE,
                    arrowcolor=self.YELLOW, selectbackground=self.FIELD, selectforeground=self.WHITE)
        s.map("TCombobox", fieldbackground=[("readonly", self.FIELD), ("disabled", "#1c222e")],
              foreground=[("disabled", self.DIM)])
        root.option_add("*TCombobox*Listbox.background", self.FIELD)
        root.option_add("*TCombobox*Listbox.foreground", self.WHITE)
        root.option_add("*TCombobox*Listbox.selectBackground", self.SEL)
        root.option_add("*TCombobox*Listbox.selectForeground", self.YELLOW)
        s.configure("Treeview", background=self.FIELD, fieldbackground=self.FIELD, foreground=self.WHITE, rowheight=22)
        s.map("Treeview", background=[("selected", self.SEL)], foreground=[("selected", self.YELLOW)])
        s.configure("Treeview.Heading", background=self.METAL, foreground=self.WHITE, font=("DejaVu Sans", 9, "bold italic"))

    def header(self, root):
        """The art strip: the rink and the fire, the puck, HITZ 20-03 and a slanted SETTINGS plate."""
        c = tk.Canvas(root, width=600, height=100, bg=self.BAR, highlightthickness=0, bd=0); c.place(x=0, y=0)
        here = os.path.dirname(os.path.abspath(__file__))
        art = next((d for d in (os.path.join(here, "native", "ui", "art"), os.path.join(here, "..", "native", "ui", "art"))
                    if os.path.isfile(os.path.join(d, "back.png"))), None)
        self._art = []
        if art:
            try:
                back = tk.PhotoImage(file=os.path.join(art, "back.png")).subsample(2)          # 760 x 600
                c.create_image(-80, -440, image=back, anchor="nw"); self._art.append(back)     # the fire at the bottom edge
                c.create_rectangle(0, 0, 600, 100, fill=self.BAR, stipple="gray50", outline="")
                puck = tk.PhotoImage(file=os.path.join(art, "puck.png")).subsample(2)          # 64 x 64
                c.create_image(12, 18, image=puck, anchor="nw"); self._art.append(puck)
                wm = tk.PhotoImage(file=os.path.join(art, "wordmark.png")).subsample(3)        # 161 x 81
                c.create_image(72, 12, image=wm, anchor="nw"); self._art.append(wm)
            except tk.TclError:
                pass
        c.create_polygon(270, 30, 470, 30, 450, 70, 250, 70, fill=self.METAL, outline=self.CHROME, width=2)
        c.create_text(360, 50, text="SETTINGS", fill=self.WHITE, font=("DejaVu Sans", 20, "bold italic"))
        c.create_line(270, 75, 470, 75, fill=self.ORANGE, width=2)
        c.create_line(0, 99, 600, 99, fill=self.ORANGE, width=2)

    def load(self):
        cp = configparser.ConfigParser(); cp.optionxform = str; cp.read(ini_path())
        for c, (label, key, texts, values, d, ok) in zip(self.combos, VIDEO):
            if not ok: c.set("Not available on Linux"); continue
            try: idx = nearest(values, cp.getint("display", key))
            except Exception: idx = d
            if key == "border" and cp.has_option("display", key):
                want = cp.get("display", key).lower()
                idx = next((n for n, name in enumerate(values) if name.lower() == want), 0)
            if key == "frame_rate" and cp.has_option("display", key) and cp.getint("display", key) >= 360: idx = 5
            if key == "smaa" and not cp.has_option("display", "smaa"):   # an older file with MSAA on -> SMAA on
                try: idx = 1 if cp.getint("display", "msaa") > 1 else 0
                except Exception: idx = d
            if key == "picture" and not cp.has_option("display", "picture"):   # an older file: Stretch image
                try: idx = values.index(2) if cp.getint("display", "stretch") else 0
                except Exception: idx = d
            c.current(idx)
        for c, (label, key, texts) in zip(self.extras, EXTRAS):
            try: v = cp.getint("extras", key)
            except Exception: v = 0
            c.current(v if 0 <= v < len(texts) else 0)
        for v, (key, label, d) in zip(self.tex, TEX):
            try: v.set(1 if cp.getint("textures", key) else 0)
            except Exception: v.set(d)
        km = configparser.ConfigParser(); km.optionxform = str
        try: km.read(ini_path("keymap.ini"))
        except configparser.Error: pass
        for n, (i, label, k0, k1) in enumerate(KEYMAP):
            for s, (opt, d) in enumerate(((i, k0), (i + "_alt", k1))):
                try: v = km.getint("keys", opt)
                except Exception: v = -1
                self.keys[n][s] = v if 0 <= v < 256 else d
        self.refresh_all(); self.scale_changed()
        self.status.config(text="Settings file: " + ini_path())

    def scale_changed(self):
        # item 27: at Render Scale 1x hi-res is off and can't be switched on, as in the F1 menu
        low = self.combos[0].current() == 0
        if low: self.tex[0].set(0)
        self.texcb[0].config(text="Use hi-res textures: Off (Needs 2x+)" if low else TEX[0][1])
        for cb in self.texcb: cb.state(["disabled"] if low else ["!disabled"])

    # ---- Controls ----
    def refresh_row(self, n):
        self.tv.item(str(n), values=(key_name(self.keys[n][0]), key_name(self.keys[n][1])))

    def refresh_all(self):
        for n in range(len(KEYMAP)): self.refresh_row(n)

    def row(self):
        sel = self.tv.selection()
        return int(sel[0]) if sel else None

    def tab_changed(self, e=None):
        self.wait = None
        t = self.nb.index("current")
        self.status.config(text=["Video: these are also in the game's F1 menu, where changes apply at once.",
                                 "Controls: select an action, click Change key (or double-click it), then press the key you want.",
                                 "Textures: hi-res textures need Render Scale 2x or higher (Video tab).",
                                 "Extras: these are also in the game's F1 menu, on the EXTRAS page."][t])

    def begin_wait(self, slot):
        n = self.row()
        if n is None: self.status.config(text="Select an action in the list first."); return
        self.wait = (n, slot)
        self.status.config(text='Press the new %s for "%s"  (Esc cancels).' % ("alternate key" if slot else "key", KEYMAP[n][1]))
        self.root.focus_set()   # the key goes to the window, not a button

    def on_key(self, e):
        if self.wait is None: return
        if e.keysym == "Escape": self.wait = None; self.status.config(text="Cancelled."); return "break"
        vk = keysym_vk(e.keysym)
        if not vk: self.status.config(text="The game can't read that key. Press another key."); return "break"
        if vk in (0x70, 0x77, 0x7A, 0x12, 0x5B, 0x5C):
            self.status.config(text="%s is used by the game itself (menus, textures, fullscreen, Alt+Enter, Esc) and can't be "
                               "assigned. Press another key." % key_name(vk)); return "break"
        n, slot = self.wait; moved = None
        for i in range(len(KEYMAP)):   # a key drives one action: take it from the old one
            for s in range(2):
                if self.keys[i][s] == vk and (i, s) != (n, slot):
                    self.keys[i][s] = 0; self.refresh_row(i); moved = KEYMAP[i][1]
        self.keys[n][slot] = vk; self.refresh_row(n); self.wait = None
        self.status.config(text='%s was moved here from "%s".' % (key_name(vk), moved) if moved
                           else '"%s" is now %s.' % (KEYMAP[n][1], key_name(vk)))
        return "break"

    def clear_key(self):
        n = self.row()
        if n is None: self.status.config(text="Select an action in the list first."); return
        self.keys[n] = [0, 0]; self.refresh_row(n)
        self.status.config(text="Cleared. That action has no key until you assign one.")

    def reset(self):
        t = self.nb.index("current"); self.wait = None
        if t == 0:
            for c, (label, key, texts, values, d, ok) in zip(self.combos, VIDEO):
                if ok: c.current(d)
            self.scale_changed(); what = "video settings"
        elif t == 1:
            self.keys = [[k0, k1] for (i, l, k0, k1) in KEYMAP]; self.refresh_all(); what = "keys"
        elif t == 3:
            for c in self.extras: c.current(0)
            what = "extras"
        else:
            for v, (key, label, d) in zip(self.tex, TEX): v.set(d)
            self.scale_changed(); what = "texture settings"
        self.status.config(text="Default %s restored. Press Save to keep them." % what)

    def save(self):
        p = ini_path(); os.makedirs(os.path.dirname(p), exist_ok=True)
        cp = configparser.ConfigParser(); cp.optionxform = str; cp.read(p)
        for s in ("display", "textures", "extras"):
            if not cp.has_section(s): cp.add_section(s)
        for c, (label, key, texts, values, d, ok) in zip(self.combos, VIDEO):
            if ok: cp.set("display", key, str(values[c.current()]))
        for v, (key, label, d) in zip(self.tex, TEX): cp.set("textures", key, str(v.get()))
        for c, (label, key, texts) in zip(self.extras, EXTRAS): cp.set("extras", key, str(c.current()))
        tmp = p + ".tmp"
        with open(tmp, "w") as f: cp.write(f, space_around_delimiters=False)
        os.replace(tmp, p)
        kp = ini_path("keymap.ini")
        km = configparser.ConfigParser(); km.optionxform = str
        try: km.read(kp)
        except configparser.Error: km = configparser.ConfigParser(); km.optionxform = str
        if not km.has_section("keys"): km.add_section("keys")
        for n, (i, label, k0, k1) in enumerate(KEYMAP):
            km.set("keys", i, str(self.keys[n][0])); km.set("keys", i + "_alt", str(self.keys[n][1]))
        with open(kp + ".tmp", "w") as f: km.write(f, space_around_delimiters=False)
        os.replace(kp + ".tmp", kp)
        self.status.config(text="Saved. The game uses these the next time it starts.")

if __name__ == "__main__":
    root = tk.Tk(); App(root); root.mainloop()
