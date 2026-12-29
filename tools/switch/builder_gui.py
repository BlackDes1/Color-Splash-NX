#!/usr/bin/env python3
"""Color Splash NX - Cross-platform GUI Builder (Windows, macOS, Linux).

Inspired by SwitchWakerHD's installer wizard. Runs on standalone Python 3.14 (Tk 9.0) with zero
external GUI dependencies, driving tools/switch/build_colorsplash.py in the background while
showing live step progress, elapsed time, and an expandable build log.
"""
import argparse
import os
import queue
import re
import shutil
import subprocess
import sys
import threading
import time
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))

# Palette inspired by SwitchWakerHD's dark theme + Color Splash paint accents
COLORS = {
    "bg": "#0E1A28",
    "header": "#122338",
    "card": "#16293F",
    "card_hi": "#1C3350",
    "line": "#24405F",
    "accent": "#3FB6E8",
    "accent_hi": "#62C8F2",
    "fg": "#EAF2F8",
    "dim": "#9FB3C8",
    "good": "#4CC38A",
    "warn": "#F2B84B",
    "bad": "#F06A6A",
    "log_bg": "#0A131E",
    "paint_r": "#E84855",
    "paint_y": "#F9DC5C",
    "paint_b": "#3FB6E8",
}

STRINGS = {
    "en": {
        "lang_btn": "DE",
        "subtitle": "Nintendo Switch Builder  ·  v1.0.0",
        "back": "Back",
        "next": "Next",
        "build": "Build for Switch",
        "cancel": "Cancel",
        "close": "Close",
        "browse": "Browse...",
        "clear": "Clear",
        "welcome_h": "Build Color Splash NX for your Switch",
        "welcome_body": (
            "This builder turns your own legally dumped Wii U copy of Paper Mario: Color Splash "
            "(PAL, CNFP01) into a native Nintendo Switch .nro and SD card folder."
        ),
        "what_h": "What happens automatically",
        "what_1": "1. Verifies your dump (extracted folder, .wua, or .wux/.wud) and extracts if needed.",
        "what_2": "2. Recompiles PowerPC code to native ARM64 and downloads the pinned devkitPro + FFmpeg 7.1-5 toolchain.",
        "what_3": "3. Builds colorsplash-nx.nro, compiles all game shaders locally, and prepares a ready-to-copy Switch SD folder.",
        "out_h": "Output SD folder",
        "out_change": "Change...",
        "free_space": "Free space on drive: %.1f GB  (needs ~12 GB for full copy, ~3 GB for NRO update)",
        "legal_note": "No copyrighted game files are included. Everything is built locally on your computer for personal use only.",
        "game_h": "Select your game dump & options",
        "game_body": "Choose the format of your Paper Mario: Color Splash (PAL, CNFP01) dump.",
        "fmt_dir": "Extracted game folder",
        "fmt_dir_d": "Folder containing code/main.rpx, content/, and meta/ (e.g. from Cemu or Dumpling)",
        "fmt_wua": "Cemu Wii U Archive (.wua)",
        "fmt_wua_d": "Single-file archive exported by Cemu (no keys needed)",
        "fmt_img": "Wii U Disc Image (.wux / .wud)",
        "fmt_img_d": "Encrypted disc image (needs .key next to it and common.key)",
        "no_path": "No game selected yet",
        "opt_h": "Build options",
        "opt_movies": "Include opening-movie playback (FFmpeg 7.1-5)",
        "opt_movies_d": "Links devkitPro's GPL FFmpeg for the 720p opening movie. Uncheck to build without FFmpeg.",
        "opt_skip_game": "Update NRO only (skip copying 11 GB game/ folder)",
        "opt_skip_game_d": "Check this if your SD card already has switch/colorsplash-nx/game/.",
        "opt_build_shaders": "Build all game shaders on this PC (recommended — eliminates stutter)",
        "opt_build_shaders_d": "Precompiles all 2,014 game shader programs (3,316 Switch GPU shaders) into shadercache_dksh.bin before you play.",
        "opt_shaders": "Custom shader cache override (optional)",
        "opt_shaders_none": "Automatic (built from your game dump above)",
        "opt_jobs": "Compile threads:",
        "prog_h": "Building Color Splash NX...",
        "prog_body": "First-time builds take about 10–20 minutes. Keep this window open.",
        "show_log": "Show build log",
        "hide_log": "Hide build log",
        "steps": [
            "Checking game dump",
            "Recompiling PowerPC code to C",
            "Building colorsplash-nx.nro (devkitPro + FFmpeg)",
            "Building offline Switch GPU shader cache",
            "Laying out SD card folder",
        ],
        "done_h": "Build complete!",
        "done_body": "Your Switch files are ready. Copy the folder below to the root of your Switch microSD card, or click Copy to SD Card.",
        "open_out": "Open Output Folder",
        "copy_sd": "Copy to SD Card...",
        "build_again": "Build Another",
        "launch_h": "How to launch on your Switch",
        "launch_body": (
            "• Recommended (Home Screen icon): Open Sphaira → select Color Splash NX → press X → "
            "Install Forwarder → Create Forwarder.\n"
            "• Homebrew Menu: Hold R while launching any installed game (full-RAM mode, not Album).\n"
            "• Settings Menu: Hold Minus (-) for 0.5 s in-game."
        ),
        "err_h": "Build failed",
        "valid_ok": "Valid game dump detected.",
        "valid_warn_title": "Warning: meta.xml does not list PAL title 000500001F600B00 (CNFP01).",
        "valid_missing": "Selected folder is missing code/main.rpx, content/, or meta/meta.xml.",
    },
    "de": {
        "lang_btn": "ES",
        "subtitle": "Nintendo Switch Builder  ·  v1.0.0",
        "back": "Zurück",
        "next": "Weiter",
        "build": "Für Switch bauen",
        "cancel": "Abbrechen",
        "close": "Schließen",
        "browse": "Auswählen...",
        "clear": "Leeren",
        "welcome_h": "Color Splash NX für deine Switch bauen",
        "welcome_body": (
            "Dieser Builder erstellt aus deinem eigenen Wii-U-Dump von Paper Mario: Color Splash "
            "(PAL, CNFP01) eine native Nintendo-Switch-.nro und den fertigen SD-Karten-Ordner."
        ),
        "what_h": "Was automatisch passiert",
        "what_1": "1. Prüft deinen Dump (entpackter Ordner, .wua oder .wux/.wud) und entpackt ihn bei Bedarf.",
        "what_2": "2. Rekompiliert den PowerPC-Code nach ARM64 und lädt die gepinnte devkitPro + FFmpeg 7.1-5 Toolchain.",
        "what_3": "3. Baut colorsplash-nx.nro, kompiliert alle Spiel-Shader lokal und erstellt den fertigen SD-Karten-Ordner.",
        "out_h": "Zielordner (SD-Ausgabe)",
        "out_change": "Ändern...",
        "free_space": "Freier Speicher: %.1f GB  (benötigt ~12 GB komplett, ~3 GB für NRO-Update)",
        "legal_note": "Keine urheberrechtlich geschützten Spieldateien enthalten. Alles wird lokal für den Eigengebrauch gebaut.",
        "game_h": "Spieldump & Optionen wählen",
        "game_body": "Wähle das Format deines Paper Mario: Color Splash (PAL, CNFP01) Dumps.",
        "fmt_dir": "Entpackter Spielordner",
        "fmt_dir_d": "Ordner mit code/main.rpx, content/ und meta/ (z. B. aus Cemu oder Dumpling)",
        "fmt_wua": "Cemu Wii-U-Archiv (.wua)",
        "fmt_wua_d": "Einzelne Archivdatei aus Cemu (keine Keys nötig)",
        "fmt_img": "Wii-U-Disc-Image (.wux / .wud)",
        "fmt_img_d": "Verschlüsseltes Image (benötigt .key daneben und common.key)",
        "no_path": "Noch kein Spiel ausgewählt",
        "opt_h": "Build-Optionen",
        "opt_movies": "Intro-Video-Wiedergabe einschließen (FFmpeg 7.1-5)",
        "opt_movies_d": "Linkt devkitPros GPL-FFmpeg für das 720p-Introvideo. Abwählen zum Bauen ohne FFmpeg.",
        "opt_skip_game": "Nur NRO aktualisieren (11 GB game/-Ordner nicht kopieren)",
        "opt_skip_game_d": "Aktivieren, wenn switch/colorsplash-nx/game/ bereits auf deiner SD-Karte liegt.",
        "opt_build_shaders": "Alle Spiel-Shader auf diesem PC bauen (empfohlen — verhindert Ruckler)",
        "opt_build_shaders_d": "Kompiliert alle 2.014 Spiel-Shader-Programme (3.316 Switch-GPU-Shader) vorab in shadercache_dksh.bin.",
        "opt_shaders": "Eigener Shader-Cache (optional)",
        "opt_shaders_none": "Automatisch (wird aus deinem Spieldump gebaut)",
        "opt_jobs": "Kompilier-Threads:",
        "prog_h": "Baue Color Splash NX...",
        "prog_body": "Der erste Build dauert etwa 10–20 Minuten. Bitte Fenster geöffnet lassen.",
        "show_log": "Build-Log anzeigen",
        "hide_log": "Build-Log ausblenden",
        "steps": [
            "Spieldump prüfen",
            "PowerPC-Code nach C rekompilieren",
            "colorsplash-nx.nro bauen (devkitPro + FFmpeg)",
            "Switch-GPU-Shader-Cache bauen",
            "SD-Karten-Ordner anlegen",
        ],
        "done_h": "Build abgeschlossen!",
        "done_body": "Deine Switch-Dateien sind fertig. Kopiere den Ordner unten ins Hauptverzeichnis deiner SD-Karte oder nutze „Auf SD-Karte kopieren“.",
        "open_out": "Ausgabeordner öffnen",
        "copy_sd": "Auf SD-Karte kopieren...",
        "build_again": "Erneut bauen",
        "launch_h": "So startest du auf der Switch",
        "launch_body": (
            "• Empfohlen (HOME-Menü-Icon): Sphaira öffnen → Color Splash NX wählen → X drücken → "
            "Install Forwarder → Create Forwarder.\n"
            "• Homebrew-Menü: R halten beim Starten eines Spiels (Full-RAM-Modus, nicht Album).\n"
            "• Einstellungsmenü: Minus (-) im Spiel 0,5 s gedrückt halten."
        ),
        "err_h": "Build fehlgeschlagen",
        "valid_ok": "Gültiger Spieldump erkannt.",
        "valid_warn_title": "Hinweis: meta.xml enthält nicht die PAL-ID 000500001F600B00 (CNFP01).",
        "valid_missing": "Im gewählten Ordner fehlen code/main.rpx, content/ oder meta/meta.xml.",
    },
    "es": {
        "lang_btn": "EN",
        "subtitle": "Constructor para Nintendo Switch  ·  v1.0.0",
        "back": "Atrás",
        "next": "Siguiente",
        "build": "Construir para Switch",
        "cancel": "Cancelar",
        "close": "Cerrar",
        "browse": "Examinar...",
        "clear": "Limpiar",
        "welcome_h": "Construye Color Splash NX para tu Switch",
        "welcome_body": (
            "Este constructor convierte tu propia copia volcada de Wii U de Paper Mario: Color Splash "
            "(PAL, CNFP01) en un .nro nativo de Nintendo Switch y carpeta lista para la SD."
        ),
        "what_h": "Qué hace automáticamente",
        "what_1": "1. Verifica tu copia (carpeta extraída, .wua o .wux/.wud) y extrae si hace falta.",
        "what_2": "2. Recompila el código PowerPC a ARM64 y descarga devkitPro + FFmpeg 7.1-5 fijados.",
        "what_3": "3. Compila colorsplash-nx.nro, genera todos los shaders del juego localmente y prepara la carpeta SD.",
        "out_h": "Carpeta de salida (SD)",
        "out_change": "Cambiar...",
        "free_space": "Espacio libre: %.1f GB  (necesita ~12 GB completo, ~3 GB solo NRO)",
        "legal_note": "No se incluyen archivos con derechos de autor. Todo se compila localmente para uso personal.",
        "game_h": "Elige tu copia del juego y opciones",
        "game_body": "Selecciona el formato de tu copia de Paper Mario: Color Splash (PAL, CNFP01).",
        "fmt_dir": "Carpeta extraída del juego",
        "fmt_dir_d": "Carpeta con code/main.rpx, content/ y meta/ (de Cemu o Dumpling)",
        "fmt_wua": "Archivo Cemu Wii U (.wua)",
        "fmt_wua_d": "Archivo único de Cemu (sin claves)",
        "fmt_img": "Imagen de disco Wii U (.wux / .wud)",
        "fmt_img_d": "Imagen cifrada (necesita .key junto a ella y common.key)",
        "no_path": "Ningún juego seleccionado",
        "opt_h": "Opciones de compilación",
        "opt_movies": "Incluir vídeo de introducción (FFmpeg 7.1-5)",
        "opt_movies_d": "Enlaza FFmpeg GPL de devkitPro para el vídeo 720p. Desmarca para compilar sin FFmpeg.",
        "opt_skip_game": "Solo actualizar NRO (no copiar carpeta game/ de 11 GB)",
        "opt_skip_game_d": "Marca esto si tu SD ya tiene switch/colorsplash-nx/game/.",
        "opt_build_shaders": "Compilar todos los shaders del juego en este PC (recomendado — sin tirones)",
        "opt_build_shaders_d": "Precompila los 2.014 programas de shaders del juego (3.316 shaders GPU de Switch) en shadercache_dksh.bin.",
        "opt_shaders": "Caché de shaders personalizada (opcional)",
        "opt_shaders_none": "Automática (compilada desde tu copia del juego)",
        "opt_jobs": "Hilos de compilación:",
        "prog_h": "Construyendo Color Splash NX...",
        "prog_body": "La primera compilación tarda unos 10–20 minutos. Mantén esta ventana abierta.",
        "show_log": "Mostrar registro",
        "hide_log": "Ocultar registro",
        "steps": [
            "Comprobando copia del juego",
            "Recompilando código PowerPC a C",
            "Compilando colorsplash-nx.nro (devkitPro + FFmpeg)",
            "Compilando caché de shaders GPU de Switch",
            "Organizando carpeta SD",
        ],
        "done_h": "¡Compilación completada!",
        "done_body": "Tus archivos de Switch están listos. Copia la carpeta inferior a la raíz de tu tarjeta microSD o pulsa Copiar a tarjeta SD.",
        "open_out": "Abrir carpeta",
        "copy_sd": "Copiar a tarjeta SD...",
        "build_again": "Construir otro",
        "launch_h": "Cómo iniciar en tu Switch",
        "launch_body": (
            "• Recomendado (icono en HOME): Abre Sphaira → elige Color Splash NX → pulsa X → "
            "Install Forwarder → Create Forwarder.\n"
            "• Homebrew Menu: Mantén R al abrir cualquier juego (modo RAM completa, no Álbum).\n"
            "• Menú de ajustes: Mantén Menos (-) 0,5 s dentro del juego."
        ),
        "err_h": "Error al construir",
        "valid_ok": "Copia del juego válida detectada.",
        "valid_warn_title": "Aviso: meta.xml no indica el ID PAL 000500001F600B00 (CNFP01).",
        "valid_missing": "Faltan code/main.rpx, content/ o meta/meta.xml en la carpeta.",
    },
}


def cli_python():
    """Return python.exe instead of pythonw.exe on Windows so child CLI tools have working stdout/stderr pipes."""
    exe = sys.executable
    if sys.platform == "win32" and os.path.basename(exe).lower() == "pythonw.exe":
        cand = os.path.join(os.path.dirname(exe), "python.exe")
        if os.path.isfile(cand):
            return cand
    return exe


def open_folder(path):
    if sys.platform == "win32":
        os.startfile(path)
    elif sys.platform == "darwin":
        subprocess.Popen(["open", path])
    else:
        subprocess.Popen(["xdg-open", path])


def free_gb(path):
    p = path
    while p and not os.path.exists(p):
        parent = os.path.dirname(p)
        if parent == p:
            break
        p = parent
    try:
        return shutil.disk_usage(p or ROOT).free / (1 << 30)
    except OSError:
        return 0.0


class BuilderApp(tk.Tk):
    def __init__(self, args):
        super().__init__()
        self.lang = "en"
        self.page = 0
        self.proc = None
        self.log_q = queue.Queue()
        self.build_start = 0.0
        self.building = False
        self.show_log = False
        self.nro_sha = ""
        self.step_states = ["pending"] * 5

        self.out_var = tk.StringVar(value=os.path.abspath(args.out or os.path.join(ROOT, "build", "sd")))
        self.fmt_var = tk.StringVar(value="dir")
        self.game_var = tk.StringVar(value=os.path.abspath(args.game_dir) if args.game_dir else "")
        self.gen_var = tk.StringVar(value=os.path.abspath(args.gen) if args.gen else "")
        self.movies_var = tk.BooleanVar(value=not args.no_movies)
        self.build_shaders_var = tk.BooleanVar(value=not args.no_shaders)
        self.skip_game_var = tk.BooleanVar(value=bool(args.skip_game_copy))
        self.shaders_var = tk.StringVar(value=os.path.abspath(args.shaders) if args.shaders else "")
        default_jobs = args.jobs if args.jobs > 0 else max(1, (os.cpu_count() or 4) // 2)
        self.jobs_var = tk.StringVar(value=str(default_jobs))

        self.title("Color Splash NX Builder")
        win_w = min(880, max(740, self.winfo_screenwidth() - 80))
        win_h = min(760, max(580, self.winfo_screenheight() - 80))
        self.geometry(f"{win_w}x{win_h}")
        self.minsize(740, 560)
        self.configure(bg=COLORS["bg"])

        self._setup_style()
        self._build_chrome()
        self._build_pages()
        self._apply_lang()
        self._show_page(0)
        self._poll_queue()

    def _tr(self, key):
        return STRINGS[self.lang][key]

    def _setup_style(self):
        self.font_ui = ("Segoe UI", 10) if sys.platform == "win32" else ("SF Pro Text", 12) if sys.platform == "darwin" else ("DejaVu Sans", 10)
        self.font_bold = (self.font_ui[0], self.font_ui[1], "bold")
        self.font_h1 = (self.font_ui[0], self.font_ui[1] + 7, "bold")
        self.font_h2 = (self.font_ui[0], self.font_ui[1] + 2, "bold")
        self.font_small = (self.font_ui[0], max(8, self.font_ui[1] - 1))
        self.font_mono = ("Consolas", 9) if sys.platform == "win32" else ("Menlo", 10) if sys.platform == "darwin" else ("DejaVu Sans Mono", 9)

        st = ttk.Style(self)
        try:
            st.theme_use("clam")
        except tk.TclError:
            pass
        st.configure("TProgressbar", troughcolor=COLORS["card"], background=COLORS["accent"],
                     bordercolor=COLORS["line"], lightcolor=COLORS["accent"], darkcolor=COLORS["accent"], thickness=10)
        st.configure("TCombobox", fieldbackground=COLORS["card_hi"], background=COLORS["card"],
                     foreground=COLORS["fg"], arrowcolor=COLORS["fg"])

    def _btn(self, parent, text, cmd, primary=False, width=None):
        bg = COLORS["accent"] if primary else COLORS["card_hi"]
        fg = "#06223A" if primary else COLORS["fg"]
        abg = COLORS["accent_hi"] if primary else COLORS["line"]
        b = tk.Button(
            parent, text=text, command=cmd, bg=bg, fg=fg, activebackground=abg, activeforeground=fg,
            relief="flat", bd=0, padx=18, pady=8, font=self.font_bold if primary else self.font_ui,
            cursor="hand2", highlightthickness=1, highlightbackground=COLORS["line"],
        )
        if width:
            b.configure(width=width)
        return b

    def _card(self, parent, pady=(0, 12)):
        f = tk.Frame(parent, bg=COLORS["card"], highlightbackground=COLORS["line"], highlightthickness=1, padx=18, pady=14)
        f.pack(fill="x", pady=pady)
        return f

    def _build_chrome(self):
        # Header
        hdr = tk.Frame(self, bg=COLORS["header"], height=86, padx=26, pady=14)
        hdr.pack(fill="x")
        hdr.pack_propagate(False)
        tk.Frame(self, bg=COLORS["line"], height=1).pack(fill="x")

        # Original paint-splash emblem (pure vector shapes, zero copyrighted art)
        logo = tk.Canvas(hdr, width=54, height=54, bg=COLORS["header"], highlightthickness=0)
        logo.pack(side="left", padx=(0, 16))
        logo.create_oval(3, 3, 51, 51, fill=COLORS["card"], outline=COLORS["line"], width=2)
        logo.create_oval(10, 12, 28, 30, fill=COLORS["paint_r"], outline="")
        logo.create_oval(25, 10, 43, 28, fill=COLORS["paint_y"], outline="")
        logo.create_oval(17, 24, 37, 44, fill=COLORS["paint_b"], outline="")

        titles = tk.Frame(hdr, bg=COLORS["header"])
        titles.pack(side="left", fill="y")
        tk.Label(titles, text="Color Splash NX", bg=COLORS["header"], fg=COLORS["fg"],
                 font=(self.font_ui[0], self.font_ui[1] + 5, "bold")).pack(anchor="w")
        self.lbl_sub = tk.Label(titles, text="", bg=COLORS["header"], fg=COLORS["dim"], font=self.font_small)
        self.lbl_sub.pack(anchor="w")

        self.btn_lang = self._btn(hdr, "DE", self._cycle_lang)
        self.btn_lang.pack(side="right")

        # Footer (packed BEFORE body with side="bottom" so Build/Next is ALWAYS visible at any window size or DPI)
        ftr = tk.Frame(self, bg=COLORS["header"], padx=26, pady=14)
        ftr.pack(side="bottom", fill="x")
        tk.Frame(self, bg=COLORS["line"], height=1).pack(side="bottom", fill="x")
        self.lbl_step_ind = tk.Label(ftr, text="", bg=COLORS["header"], fg=COLORS["dim"], font=self.font_small)
        self.lbl_step_ind.pack(side="left")

        self.btn_primary = self._btn(ftr, "", self._on_primary, primary=True)
        self.btn_primary.pack(side="right", padx=(10, 0))
        self.btn_back = self._btn(ftr, "", self._on_back)
        self.btn_back.pack(side="right")

        # Scrollable body container (fills space between header and pinned footer)
        body_wrap = tk.Frame(self, bg=COLORS["bg"])
        body_wrap.pack(side="top", fill="both", expand=True)
        self.body_canvas = tk.Canvas(body_wrap, bg=COLORS["bg"], highlightthickness=0, bd=0)
        self.body_scroll = tk.Scrollbar(body_wrap, orient="vertical", command=self.body_canvas.yview)
        self.body_canvas.configure(yscrollcommand=self.body_scroll.set)
        self.body_canvas.pack(side="left", fill="both", expand=True)

        self.body = tk.Frame(self.body_canvas, bg=COLORS["bg"], padx=32, pady=20)
        self._body_win = self.body_canvas.create_window((0, 0), window=self.body, anchor="nw")

        def _sync_scroll(_ev=None):
            self.body_canvas.configure(scrollregion=self.body_canvas.bbox("all"))
            req_h = self.body.winfo_reqheight()
            vis_h = self.body_canvas.winfo_height()
            if req_h > vis_h and vis_h > 1:
                if not self.body_scroll.winfo_ismapped():
                    self.body_scroll.pack(side="right", fill="y")
            else:
                if self.body_scroll.winfo_ismapped():
                    self.body_scroll.pack_forget()

        def _sync_width(ev):
            self.body_canvas.itemconfigure(self._body_win, width=ev.width)
            _sync_scroll()

        self.body.bind("<Configure>", _sync_scroll)
        self.body_canvas.bind("<Configure>", _sync_width)

        def _on_wheel(ev):
            if self.body.winfo_reqheight() > self.body_canvas.winfo_height():
                delta = -1 if (getattr(ev, "delta", 0) > 0 or getattr(ev, "num", 0) == 4) else 1
                self.body_canvas.yview_scroll(delta, "units")

        self.bind_all("<MouseWheel>", _on_wheel)
        self.bind_all("<Button-4>", _on_wheel)
        self.bind_all("<Button-5>", _on_wheel)

    def _build_pages(self):
        self.pages = []

        # ---- Page 0: Welcome ----
        p0 = tk.Frame(self.body, bg=COLORS["bg"])
        self.lbl_w_h = tk.Label(p0, bg=COLORS["bg"], fg=COLORS["fg"], font=self.font_h1, anchor="w")
        self.lbl_w_h.pack(fill="x", pady=(0, 8))
        self.lbl_w_body = tk.Label(p0, bg=COLORS["bg"], fg=COLORS["dim"], font=self.font_ui, anchor="w", justify="left", wraplength=760)
        self.lbl_w_body.pack(fill="x", pady=(0, 18))

        c_what = self._card(p0)
        self.lbl_what_h = tk.Label(c_what, bg=COLORS["card"], fg=COLORS["fg"], font=self.font_bold, anchor="w")
        self.lbl_what_h.pack(fill="x", pady=(0, 8))
        self.lbl_what_items = []
        for _ in range(3):
            lbl = tk.Label(c_what, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_ui, anchor="w", justify="left", wraplength=730)
            lbl.pack(fill="x", pady=2)
            self.lbl_what_items.append(lbl)

        c_out = self._card(p0)
        row = tk.Frame(c_out, bg=COLORS["card"])
        row.pack(fill="x")
        left = tk.Frame(row, bg=COLORS["card"])
        left.pack(side="left", fill="x", expand=True)
        self.lbl_out_h = tk.Label(left, bg=COLORS["card"], fg=COLORS["fg"], font=self.font_bold, anchor="w")
        self.lbl_out_h.pack(fill="x")
        self.lbl_out_val = tk.Label(left, textvariable=self.out_var, bg=COLORS["card"], fg=COLORS["accent"], font=self.font_small, anchor="w")
        self.lbl_out_val.pack(fill="x", pady=(2, 0))
        self.lbl_space = tk.Label(left, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w")
        self.lbl_space.pack(fill="x", pady=(2, 0))
        self.btn_out = self._btn(row, "", self._pick_out)
        self.btn_out.pack(side="right", padx=(12, 0))

        self.lbl_legal = tk.Label(p0, bg=COLORS["bg"], fg=COLORS["dim"], font=self.font_small, anchor="w", justify="left", wraplength=760)
        self.lbl_legal.pack(fill="x", pady=(8, 0))
        self.pages.append(p0)

        # ---- Page 1: Game & Options ----
        p1 = tk.Frame(self.body, bg=COLORS["bg"])
        self.lbl_g_h = tk.Label(p1, bg=COLORS["bg"], fg=COLORS["fg"], font=self.font_h1, anchor="w")
        self.lbl_g_h.pack(fill="x", pady=(0, 4))
        self.lbl_g_body = tk.Label(p1, bg=COLORS["bg"], fg=COLORS["dim"], font=self.font_small, anchor="w")
        self.lbl_g_body.pack(fill="x", pady=(0, 12))

        c_fmt = self._card(p1, pady=(0, 10))
        self.fmt_widgets = {}
        for key in ("dir", "wua", "img"):
            rf = tk.Frame(c_fmt, bg=COLORS["card"])
            rf.pack(fill="x", pady=3)
            rb = tk.Radiobutton(
                rf, variable=self.fmt_var, value=key, command=self._on_fmt_change,
                bg=COLORS["card"], fg=COLORS["fg"], selectcolor=COLORS["bg"],
                activebackground=COLORS["card"], activeforeground=COLORS["fg"],
                font=self.font_bold, anchor="w", cursor="hand2",
            )
            rb.pack(side="left")
            desc = tk.Label(rf, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w")
            desc.pack(side="left", padx=(8, 0))
            self.fmt_widgets[key] = (rb, desc)

        prow = tk.Frame(c_fmt, bg=COLORS["card"])
        prow.pack(fill="x", pady=(10, 0))
        self.lbl_game_path = tk.Label(prow, bg=COLORS["log_bg"], fg=COLORS["fg"], font=self.font_small,
                                      anchor="w", padx=10, pady=7)
        self.lbl_game_path.pack(side="left", fill="x", expand=True)
        self.btn_browse_game = self._btn(prow, "", self._pick_game)
        self.btn_browse_game.pack(side="right", padx=(10, 0))

        self.lbl_game_status = tk.Label(c_fmt, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w")
        self.lbl_game_status.pack(fill="x", pady=(6, 0))

        c_opt = self._card(p1, pady=(0, 8))
        self.lbl_opt_h = tk.Label(c_opt, bg=COLORS["card"], fg=COLORS["fg"], font=self.font_bold, anchor="w")
        self.lbl_opt_h.pack(fill="x", pady=(0, 6))

        self.chk_movies = tk.Checkbutton(
            c_opt, variable=self.movies_var, bg=COLORS["card"], fg=COLORS["fg"], selectcolor=COLORS["bg"],
            activebackground=COLORS["card"], activeforeground=COLORS["fg"], font=self.font_ui, anchor="w", cursor="hand2",
        )
        self.chk_movies.pack(fill="x")
        self.lbl_movies_d = tk.Label(c_opt, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w", padx=22)
        self.lbl_movies_d.pack(fill="x", pady=(0, 6))

        self.chk_build_shaders = tk.Checkbutton(
            c_opt, variable=self.build_shaders_var, bg=COLORS["card"], fg=COLORS["fg"], selectcolor=COLORS["bg"],
            activebackground=COLORS["card"], activeforeground=COLORS["fg"], font=self.font_ui, anchor="w", cursor="hand2",
        )
        self.chk_build_shaders.pack(fill="x")
        self.lbl_build_shaders_d = tk.Label(c_opt, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w", padx=22)
        self.lbl_build_shaders_d.pack(fill="x", pady=(0, 6))

        self.chk_skip = tk.Checkbutton(
            c_opt, variable=self.skip_game_var, bg=COLORS["card"], fg=COLORS["fg"], selectcolor=COLORS["bg"],
            activebackground=COLORS["card"], activeforeground=COLORS["fg"], font=self.font_ui, anchor="w", cursor="hand2",
        )
        self.chk_skip.pack(fill="x")
        self.lbl_skip_d = tk.Label(c_opt, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w", padx=22)
        self.lbl_skip_d.pack(fill="x", pady=(0, 8))

        srow = tk.Frame(c_opt, bg=COLORS["card"])
        srow.pack(fill="x", pady=(2, 6))
        self.lbl_shaders_h = tk.Label(srow, bg=COLORS["card"], fg=COLORS["fg"], font=self.font_small, anchor="w")
        self.lbl_shaders_h.pack(fill="x")
        srow2 = tk.Frame(c_opt, bg=COLORS["card"])
        srow2.pack(fill="x")
        self.lbl_shaders_val = tk.Label(srow2, bg=COLORS["log_bg"], fg=COLORS["dim"], font=self.font_small, anchor="w", padx=8, pady=5)
        self.lbl_shaders_val.pack(side="left", fill="x", expand=True)
        self.btn_sh_clear = self._btn(srow2, "", self._clear_shaders)
        self.btn_sh_clear.pack(side="right", padx=(6, 0))
        self.btn_sh_pick = self._btn(srow2, "", self._pick_shaders)
        self.btn_sh_pick.pack(side="right", padx=(6, 0))

        jrow = tk.Frame(c_opt, bg=COLORS["card"])
        jrow.pack(fill="x", pady=(8, 0))
        self.lbl_jobs = tk.Label(jrow, bg=COLORS["card"], fg=COLORS["fg"], font=self.font_small)
        self.lbl_jobs.pack(side="left")
        max_c = max(2, os.cpu_count() or 4)
        opts = [str(n) for n in sorted(set([1, 2, 4, 6, 8, max_c])) if n <= max_c]
        self.cmb_jobs = ttk.Combobox(jrow, textvariable=self.jobs_var, values=opts, width=6, state="readonly")
        self.cmb_jobs.pack(side="left", padx=(8, 0))
        self.pages.append(p1)

        # ---- Page 2: Progress ----
        p2 = tk.Frame(self.body, bg=COLORS["bg"])
        self.lbl_p_h = tk.Label(p2, bg=COLORS["bg"], fg=COLORS["fg"], font=self.font_h1, anchor="w")
        self.lbl_p_h.pack(fill="x", pady=(0, 4))
        self.lbl_p_body = tk.Label(p2, bg=COLORS["bg"], fg=COLORS["dim"], font=self.font_small, anchor="w")
        self.lbl_p_body.pack(fill="x", pady=(0, 12))

        c_steps = self._card(p2, pady=(0, 10))
        self.step_labels = []
        for _ in range(5):
            r = tk.Frame(c_steps, bg=COLORS["card"])
            r.pack(fill="x", pady=3)
            ic = tk.Label(r, text="○", bg=COLORS["card"], fg=COLORS["dim"], font=self.font_bold, width=3)
            ic.pack(side="left")
            tx = tk.Label(r, text="", bg=COLORS["card"], fg=COLORS["dim"], font=self.font_ui, anchor="w")
            tx.pack(side="left", fill="x", expand=True)
            self.step_labels.append((ic, tx))

        sbar = tk.Frame(p2, bg=COLORS["bg"])
        sbar.pack(fill="x", pady=(2, 4))
        self.lbl_status = tk.Label(sbar, text="", bg=COLORS["bg"], fg=COLORS["fg"], font=self.font_small, anchor="w")
        self.lbl_status.pack(side="left", fill="x", expand=True)
        self.lbl_elapsed = tk.Label(sbar, text="00:00", bg=COLORS["bg"], fg=COLORS["dim"], font=self.font_small)
        self.lbl_elapsed.pack(side="right")

        self.pbar = ttk.Progressbar(p2, mode="indeterminate")
        self.pbar.pack(fill="x", pady=(0, 10))

        lbar = tk.Frame(p2, bg=COLORS["bg"])
        lbar.pack(fill="x")
        self.btn_toggle_log = self._btn(lbar, "", self._toggle_log)
        self.btn_toggle_log.pack(side="left")

        self.log_frame = tk.Frame(p2, bg=COLORS["log_bg"], highlightbackground=COLORS["line"], highlightthickness=1)
        self.txt_log = tk.Text(self.log_frame, bg=COLORS["log_bg"], fg=COLORS["fg"], font=self.font_mono,
                               relief="flat", bd=6, wrap="none", state="disabled", height=10)
        sb = tk.Scrollbar(self.log_frame, command=self.txt_log.yview)
        self.txt_log.configure(yscrollcommand=sb.set)
        sb.pack(side="right", fill="y")
        self.txt_log.pack(side="left", fill="both", expand=True)
        self.pages.append(p2)

        # ---- Page 3: Done ----
        p3 = tk.Frame(self.body, bg=COLORS["bg"])
        self.lbl_d_h = tk.Label(p3, bg=COLORS["bg"], fg=COLORS["good"], font=self.font_h1, anchor="w")
        self.lbl_d_h.pack(fill="x", pady=(0, 6))
        self.lbl_d_body = tk.Label(p3, bg=COLORS["bg"], fg=COLORS["dim"], font=self.font_ui, anchor="w", justify="left", wraplength=760)
        self.lbl_d_body.pack(fill="x", pady=(0, 14))

        c_done = self._card(p3)
        self.lbl_done_path = tk.Label(c_done, textvariable=self.out_var, bg=COLORS["card"], fg=COLORS["accent"], font=self.font_bold, anchor="w")
        self.lbl_done_path.pack(fill="x")
        self.lbl_done_sha = tk.Label(c_done, text="", bg=COLORS["card"], fg=COLORS["dim"], font=self.font_small, anchor="w")
        self.lbl_done_sha.pack(fill="x", pady=(4, 12))
        brow = tk.Frame(c_done, bg=COLORS["card"])
        brow.pack(fill="x")
        self.btn_open_out = self._btn(brow, "", lambda: open_folder(self.out_var.get()), primary=True)
        self.btn_open_out.pack(side="left")
        self.btn_copy_sd = self._btn(brow, "", self._copy_to_sd)
        self.btn_copy_sd.pack(side="left", padx=(10, 0))

        c_launch = self._card(p3)
        self.lbl_launch_h = tk.Label(c_launch, bg=COLORS["card"], fg=COLORS["fg"], font=self.font_bold, anchor="w")
        self.lbl_launch_h.pack(fill="x", pady=(0, 6))
        self.lbl_launch_body = tk.Label(c_launch, bg=COLORS["card"], fg=COLORS["dim"], font=self.font_ui, anchor="w", justify="left", wraplength=730)
        self.lbl_launch_body.pack(fill="x")
        self.pages.append(p3)

    def _apply_lang(self):
        self.btn_lang.configure(text=self._tr("lang_btn"))
        self.lbl_sub.configure(text=self._tr("subtitle"))
        self.lbl_w_h.configure(text=self._tr("welcome_h"))
        self.lbl_w_body.configure(text=self._tr("welcome_body"))
        self.lbl_what_h.configure(text=self._tr("what_h"))
        for i, lbl in enumerate(self.lbl_what_items, 1):
            lbl.configure(text=self._tr(f"what_{i}"))
        self.lbl_out_h.configure(text=self._tr("out_h"))
        self.btn_out.configure(text=self._tr("out_change"))
        self.lbl_space.configure(text=self._tr("free_space") % free_gb(self.out_var.get()))
        self.lbl_legal.configure(text=self._tr("legal_note"))

        self.lbl_g_h.configure(text=self._tr("game_h"))
        self.lbl_g_body.configure(text=self._tr("game_body"))
        for k in ("dir", "wua", "img"):
            rb, desc = self.fmt_widgets[k]
            rb.configure(text=self._tr(f"fmt_{k}"))
            desc.configure(text=self._tr(f"fmt_{k}_d"))
        self.btn_browse_game.configure(text=self._tr("browse"))
        self.lbl_opt_h.configure(text=self._tr("opt_h"))
        self.chk_movies.configure(text=self._tr("opt_movies"))
        self.lbl_movies_d.configure(text=self._tr("opt_movies_d"))
        self.chk_build_shaders.configure(text=self._tr("opt_build_shaders"))
        self.lbl_build_shaders_d.configure(text=self._tr("opt_build_shaders_d"))
        self.chk_skip.configure(text=self._tr("opt_skip_game"))
        self.lbl_skip_d.configure(text=self._tr("opt_skip_game_d"))
        self.lbl_shaders_h.configure(text=self._tr("opt_shaders"))
        self.btn_sh_pick.configure(text=self._tr("browse"))
        self.btn_sh_clear.configure(text=self._tr("clear"))
        self.lbl_jobs.configure(text=self._tr("opt_jobs"))

        self.lbl_p_h.configure(text=self._tr("prog_h"))
        self.lbl_p_body.configure(text=self._tr("prog_body"))
        self.btn_toggle_log.configure(text=self._tr("hide_log") if self.show_log else self._tr("show_log"))
        self._refresh_steps()

        self.lbl_d_h.configure(text=self._tr("done_h"))
        self.lbl_d_body.configure(text=self._tr("done_body"))
        self.btn_open_out.configure(text=self._tr("open_out"))
        self.btn_copy_sd.configure(text=self._tr("copy_sd"))
        self.lbl_launch_h.configure(text=self._tr("launch_h"))
        self.lbl_launch_body.configure(text=self._tr("launch_body"))

        self._refresh_paths()
        self._refresh_footer()

    def _cycle_lang(self):
        order = ("en", "de", "es")
        self.lang = order[(order.index(self.lang) + 1) % len(order)]
        self._apply_lang()

    def _show_page(self, idx):
        self.page = idx
        for i, p in enumerate(self.pages):
            if i == idx:
                p.pack(fill="both", expand=True)
            else:
                p.pack_forget()
        self.body_canvas.yview_moveto(0.0)
        self._refresh_footer()

    def _refresh_footer(self):
        self.lbl_step_ind.configure(text=f"Step {self.page + 1} / 4")
        if self.page == 0:
            self.btn_back.pack_forget()
            self.btn_primary.configure(text=self._tr("next"), state="normal")
        elif self.page == 1:
            self.btn_back.configure(text=self._tr("back"), state="normal")
            self.btn_back.pack(side="right")
            ok = self._validate_game()[0]
            self.btn_primary.configure(text=self._tr("build"), state="normal" if ok else "disabled")
        elif self.page == 2:
            self.btn_back.pack_forget()
            self.btn_primary.configure(text=self._tr("cancel") if self.building else self._tr("back"), state="normal")
        else:
            self.btn_back.configure(text=self._tr("build_again"), state="normal")
            self.btn_back.pack(side="right")
            self.btn_primary.configure(text=self._tr("close"), state="normal")

    def _pick_out(self):
        d = filedialog.askdirectory(initialdir=self.out_var.get() or ROOT, title=self._tr("out_h"))
        if d:
            self.out_var.set(os.path.abspath(d))
            self.lbl_space.configure(text=self._tr("free_space") % free_gb(d))

    def _on_fmt_change(self):
        self.game_var.set("")
        self._refresh_paths()

    def _pick_game(self):
        fmt = self.fmt_var.get()
        if fmt == "dir":
            p = filedialog.askdirectory(title=self._tr("fmt_dir"))
        elif fmt == "wua":
            p = filedialog.askopenfilename(title=self._tr("fmt_wua"), filetypes=[("Wii U Archive", "*.wua"), ("All files", "*.*")])
        else:
            p = filedialog.askopenfilename(title=self._tr("fmt_img"), filetypes=[("Wii U Disc Image", "*.wux *.wud"), ("All files", "*.*")])
        if p:
            self.game_var.set(os.path.abspath(p))
            self._refresh_paths()

    def _pick_shaders(self):
        p = filedialog.askopenfilename(
            title=self._tr("opt_shaders"),
            filetypes=[("Shader Cache", "*.bin"), ("All files", "*.*")],
        )
        if p:
            self.shaders_var.set(os.path.abspath(p))
            self._refresh_paths()

    def _clear_shaders(self):
        self.shaders_var.set("")
        self._refresh_paths()

    def _validate_game(self):
        p = self.game_var.get().strip()
        if not p or not os.path.exists(p):
            return False, "", COLORS["dim"]
        fmt = self.fmt_var.get()
        if fmt == "dir":
            rpx = os.path.join(p, "code", "main.rpx")
            content = os.path.join(p, "content")
            meta = os.path.join(p, "meta", "meta.xml")
            if not (os.path.isfile(rpx) and os.path.isdir(content) and os.path.isfile(meta)):
                return False, self._tr("valid_missing"), COLORS["bad"]
            xml = open(meta, "r", encoding="utf-8", errors="ignore").read()
            if "000500001F600B00" not in xml.upper():
                return True, self._tr("valid_warn_title"), COLORS["warn"]
            return True, self._tr("valid_ok"), COLORS["good"]
        return os.path.isfile(p), self._tr("valid_ok"), COLORS["good"]

    def _refresh_paths(self):
        gp = self.game_var.get().strip()
        self.lbl_game_path.configure(text=gp if gp else self._tr("no_path"), fg=COLORS["fg"] if gp else COLORS["dim"])
        ok, msg, col = self._validate_game()
        self.lbl_game_status.configure(text=msg, fg=col)
        sp = self.shaders_var.get().strip()
        self.lbl_shaders_val.configure(text=sp if sp else self._tr("opt_shaders_none"), fg=COLORS["fg"] if sp else COLORS["dim"])
        if self.page == 1:
            self.btn_primary.configure(state="normal" if ok else "disabled")

    def _toggle_log(self):
        self.show_log = not self.show_log
        self.btn_toggle_log.configure(text=self._tr("hide_log") if self.show_log else self._tr("show_log"))
        if self.show_log:
            self.log_frame.pack(fill="both", expand=True, pady=(8, 0))
        else:
            self.log_frame.pack_forget()

    def _refresh_steps(self):
        names = self._tr("steps")
        for i, (ic, tx) in enumerate(self.step_labels):
            st = self.step_states[i]
            if st == "done":
                ic.configure(text="✓", fg=COLORS["good"])
                tx.configure(text=names[i], fg=COLORS["fg"])
            elif st == "active":
                ic.configure(text="●", fg=COLORS["accent"])
                tx.configure(text=names[i], fg=COLORS["accent"])
            elif st == "error":
                ic.configure(text="✗", fg=COLORS["bad"])
                tx.configure(text=names[i], fg=COLORS["bad"])
            else:
                ic.configure(text="○", fg=COLORS["dim"])
                tx.configure(text=names[i], fg=COLORS["dim"])

    def _on_back(self):
        if self.page == 1:
            self._show_page(0)
        elif self.page == 3:
            self._show_page(1)

    def _on_primary(self):
        if self.page == 0:
            self._show_page(1)
        elif self.page == 1:
            self._start_build()
        elif self.page == 2:
            if self.building and self.proc:
                try:
                    self.proc.terminate()
                except OSError:
                    pass
            else:
                self._show_page(1)
        else:
            self.destroy()

    def _start_build(self):
        cmd = [cli_python(), "-I", os.path.join(ROOT, "tools", "switch", "build_colorsplash.py")]
        fmt = self.fmt_var.get()
        if fmt == "dir":
            cmd += ["--game-dir", self.game_var.get().strip()]
        elif fmt == "wua":
            cmd += ["--wua", self.game_var.get().strip()]
        else:
            cmd += ["--image", self.game_var.get().strip()]
        cmd += ["--out", self.out_var.get().strip(), "--jobs", self.jobs_var.get().strip()]
        if self.gen_var.get().strip():
            cmd += ["--gen", self.gen_var.get().strip()]
        if not self.movies_var.get():
            cmd.append("--no-movies")
        if self.skip_game_var.get():
            cmd.append("--skip-game-copy")
        if self.shaders_var.get().strip():
            cmd += ["--shaders", self.shaders_var.get().strip()]
        elif not self.build_shaders_var.get():
            cmd.append("--no-shaders")

        self.step_states = ["pending"] * 5
        self.nro_sha = ""
        self.building = True
        self.build_start = time.time()
        self.txt_log.configure(state="normal")
        self.txt_log.delete("1.0", "end")
        self.txt_log.configure(state="disabled")
        self._refresh_steps()
        self._show_page(2)
        self.pbar.start(12)

        threading.Thread(target=self._run_worker, args=(cmd,), daemon=True).start()

    def _run_worker(self, cmd):
        try:
            creation = subprocess.CREATE_NO_WINDOW if sys.platform == "win32" else 0
            self.proc = subprocess.Popen(
                cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                text=True, encoding="utf-8", errors="replace", bufsize=1, creationflags=creation,
            )
            for line in self.proc.stdout:
                self.log_q.put(("line", line))
            rc = self.proc.wait()
            self.log_q.put(("done", rc))
        except Exception as e:
            self.log_q.put(("line", f"Error: {e}\n"))
            self.log_q.put(("done", 1))

    def _poll_queue(self):
        step_re = re.compile(r"^\[(\d+)/5\]\s+(.*)$")
        try:
            while True:
                kind, payload = self.log_q.get_nowait()
                if kind == "line":
                    self.txt_log.configure(state="normal")
                    self.txt_log.insert("end", payload)
                    self.txt_log.see("end")
                    self.txt_log.configure(state="disabled")
                    s = payload.strip()
                    if s:
                        self.lbl_status.configure(text=s[:110])
                    m = step_re.match(s)
                    if m:
                        idx = int(m.group(1)) - 1
                        for k in range(idx):
                            self.step_states[k] = "done"
                        if 0 <= idx < 5:
                            self.step_states[idx] = "active"
                        self._refresh_steps()
                    if s.startswith("NRO SHA-256:"):
                        self.nro_sha = s
                elif kind == "done":
                    self.building = False
                    self.pbar.stop()
                    if payload == 0:
                        self.step_states = ["done"] * 5
                        self._refresh_steps()
                        self.lbl_done_sha.configure(text=self.nro_sha)
                        self._show_page(3)
                    else:
                        for i, st in enumerate(self.step_states):
                            if st == "active":
                                self.step_states[i] = "error"
                        self._refresh_steps()
                        if not self.show_log:
                            self._toggle_log()
                        self.lbl_status.configure(text=f"{self._tr('err_h')} (exit {payload})")
                        self._refresh_footer()
        except queue.Empty:
            pass
        if self.building:
            el = int(time.time() - self.build_start)
            self.lbl_elapsed.configure(text=f"{el // 60:02d}:{el % 60:02d}")
        self.after(100, self._poll_queue)

    def _copy_to_sd(self):
        dst = filedialog.askdirectory(title=self._tr("copy_sd"))
        if not dst:
            return
        src = os.path.join(self.out_var.get(), "switch", "colorsplash-nx")
        target = os.path.join(dst, "switch", "colorsplash-nx")
        try:
            shutil.copytree(src, target, dirs_exist_ok=True)
            messagebox.showinfo("Color Splash NX", f"Copied to:\n{target}")
        except Exception as e:
            messagebox.showerror("Color Splash NX", str(e))


def main(argv=None):
    ap = argparse.ArgumentParser(description="Color Splash NX GUI Builder")
    ap.add_argument("--game-dir", default="")
    ap.add_argument("--out", default="")
    ap.add_argument("--gen", default="")
    ap.add_argument("--shaders", default="")
    ap.add_argument("--no-shaders", action="store_true")
    ap.add_argument("--no-movies", action="store_true")
    ap.add_argument("--skip-game-copy", action="store_true")
    ap.add_argument("--jobs", type=int, default=0)
    ap.add_argument("--smoke-test", action="store_true", help="render all GUI pages offscreen and exit 0")
    args = ap.parse_args(argv)
    app = BuilderApp(args)
    if args.smoke_test:
        app.update()
        for i in range(4):
            app._show_page(i)
            app.update()
            win_h = app.winfo_height()
            btn_bottom = (app.btn_primary.winfo_rooty() - app.winfo_rooty()) + app.btn_primary.winfo_height()
            assert app.btn_primary.winfo_ismapped() and btn_bottom <= win_h, (
                f"Page {i}: primary button clipped ({btn_bottom} > {win_h})"
            )
        app._cycle_lang()
        app._cycle_lang()
        app._cycle_lang()
        app.destroy()
        print("GUI smoke test PASS (4 pages, 3 languages, primary button visible on all pages)")
        return 0
    app.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
