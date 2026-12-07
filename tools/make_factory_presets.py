#!/usr/bin/env python3
"""Generates the factory presets in resources/presets/ (JSON, format "nami-preset" v1).

Presets only store values that differ from the defaults, so this script is the
readable source of the factory bank: edit it and re-run
    python3 tools/make_factory_presets.py
Parameter ids / choice indices must match src/state/ParamSpecs.cpp and the
modulation lists in src/state/ModulationIds.h (both are append-only).
"""
import json
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "resources" / "presets"

# ---- lists mirrored from the C++ (order matters) ------------------------------
TABLES = ["Basic Shapes", "PWM", "Harmonic Sweep", "Formant", "FM Growl", "Sync Saw", "Wavefold", "Digital",
          "Spectral", "Organ"]
WARPS = ["Off", "Sync", "Bend +", "Bend -", "PWM", "Asym", "Mirror", "FM", "RM", "Quantize"]
FILTERS = ["LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "BP 24", "Notch 12", "Notch 24", "Ladder 12", "Ladder 24"]
DIVS = ["8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/2 D", "1/2 T", "1/4", "1/4 D", "1/4 T", "1/8", "1/8 D",
        "1/8 T", "1/16", "1/16 D", "1/16 T", "1/32"]
SOURCES = ["None", "Env 1", "Env 2", "Env 3", "Env 4", "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Velocity", "Note",
           "Aftertouch", "Mod Wheel", "Pitch Bend", "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Random", "Slide"]
_OSC_DESTS = ["level", "pan", "wt_pos", "fine", "coarse", "phase", "detune", "blend", "spread", "warp_amount"]
DESTS = (["None"] + [f"osc_a_{d}" for d in _OSC_DESTS] + [f"osc_b_{d}" for d in _OSC_DESTS]
         + ["sub_level", "sub_pan", "noise_level", "noise_pan",
            "filter_cutoff", "filter_resonance", "filter_drive", "filter_mix", "filter_keytrack"]
         + [f"lfo{i}_rate" for i in range(1, 5)]
         + [f"env{e}_{s}" for e in range(1, 5) for s in ("attack", "decay", "sustain", "release")]
         + ["dist_drive", "dist_mix", "chorus_mix", "phaser_freq", "phaser_mix", "flanger_mix", "delay_feedback",
            "delay_mix", "reverb_size", "reverb_mix", "comp_depth", "eq_low_gain", "eq_mid_gain", "eq_high_gain",
            "ffx_cutoff", "ffx_resonance", "ffx_mix"])
DIST = ["Tube", "Soft Clip", "Hard Clip", "Diode", "Fold", "Crush", "Downsample"]
NOISE = ["White", "Pink", "Brown", "Crackle", "Digital"]


def check_lists_against_sources():
    """Cheap guard: the destination list must have as many entries as the C++ one."""
    text = (ROOT / "src" / "state" / "ModulationIds.h").read_text()
    body = text[text.index("kModDestinations[]"):text.index("};", text.index("kModDestinations[]"))]
    body = re.sub(r"//[^\n]*", "", body)
    count = len(re.findall(r"P::\w+|envParam\(|lfoParam\(", body))
    assert count == len(DESTS), f"destination list out of sync: C++ {count}, script {len(DESTS)}"


class Preset:
    def __init__(self, name, category, tags, description=""):
        self.name, self.category, self.tags, self.description = name, category, tags, description
        self.params = {}
        self.slot = 0

    def set(self, **kw):
        for k, v in kw.items():
            self.params[k] = v
        return self

    def osc(self, which, table="Basic Shapes", **kw):
        p = f"osc_{which}_"
        self.params[p + "on"] = 1
        self.params[p + "table"] = TABLES.index(table)
        if "warp" in kw:
            self.params[p + "warp_mode"] = WARPS.index(kw.pop("warp"))
        for k, v in kw.items():
            self.params[p + k] = v
        return self

    def filt(self, kind, cutoff, res=0.1, **kw):
        self.params.update(filter_on=1, filter_type=FILTERS.index(kind), filter_cutoff=cutoff, filter_resonance=res)
        for k, v in kw.items():
            self.params["filter_" + k] = v
        return self

    def env(self, n, a, d, s, r, **curves):
        self.params.update({f"env{n}_attack": a, f"env{n}_decay": d, f"env{n}_sustain": s, f"env{n}_release": r})
        for k, v in curves.items():
            self.params[f"env{n}_{k}_curve"] = v
        return self

    def lfo(self, n, rate=None, div=None, mode=None, phase=None):
        if div is not None:
            self.params[f"lfo{n}_sync"] = 1
            self.params[f"lfo{n}_sync_div"] = DIVS.index(div)
        if rate is not None:
            self.params[f"lfo{n}_rate"] = rate
        if mode is not None:
            self.params[f"lfo{n}_mode"] = ["Trig", "Env", "Free"].index(mode)
        if phase is not None:
            self.params[f"lfo{n}_phase"] = phase
        return self

    def mod(self, src, dest, amount, aux="None", curve=0.0, bipolar=False):
        self.slot += 1
        s = f"mod{self.slot}_"
        self.params[s + "source"] = SOURCES.index(src)
        self.params[s + "dest"] = DESTS.index(dest)
        self.params[s + "amount"] = amount
        if aux != "None":
            self.params[s + "aux"] = SOURCES.index(aux)
        if curve:
            self.params[s + "curve"] = curve
        if bipolar:
            self.params[s + "bipolar"] = 1
        return self

    def fx(self, name, **kw):
        prefix = {"dist": "dist_", "chorus": "chorus_", "phaser": "phaser_", "flanger": "flanger_", "delay": "delay_",
                  "reverb": "reverb_", "comp": "comp_", "eq": "eq_", "ffx": "ffx_"}[name]
        self.params[prefix + "on"] = 1
        if "model" in kw:
            kw["model"] = DIST.index(kw["model"])
        if "div" in kw:
            kw["div"] = DIVS.index(kw["div"])
        if "type" in kw:
            kw["type"] = FILTERS.index(kw["type"])
        if "mode" in kw:
            kw["mode"] = ["Single", "OTT"].index(kw["mode"])
        for k, v in kw.items():
            self.params[prefix + k] = v
        return self

    def json(self):
        return {"format": "nami-preset", "version": 1, "name": self.name, "author": "Kotoba Audio",
                "category": self.category, "tags": self.tags, "description": self.description,
                "params": self.params, "lfoShapes": [], "fxOrder": [0, 8, 7, 1, 2, 3, 4, 5, 6], "wavetables": []}


def bank():
    P = []
    # ------------------------------------------------------------------ Bass (7)
    P.append(Preset("Sub Rumble", "Bass", ["sub", "clean", "deep"], "Pure sine sub with a touch of tube warmth.")
             .osc("a", wt_pos=0.0, octave=-1, level=0.8).set(voice_mode=1, glide_time=40)
             .set(sub_on=1, sub_shape=0, sub_level=0.5)
             .env(1, 2, 400, 0.9, 80)
             .fx("dist", model="Tube", drive=0.25, mix=0.5))
    P.append(Preset("Reese Mover", "Bass", ["reese", "dnb", "dark", "unison"], "Detuned saws through a moving ladder.")
             .osc("a", wt_pos=0.667, octave=-1, unison=4, detune=0.22, blend=0.9, spread=0.4)
             .osc("b", wt_pos=0.667, octave=-1, fine=-9, unison=2, detune=0.1, level=0.6)
             .filt("Ladder 24", 600, 0.35, drive=0.3)
             .lfo(1, div="1 bar").mod("LFO 1", "filter_cutoff", 0.2)
             .mod("Mod Wheel", "osc_a_detune", 0.5)
             .env(1, 2, 300, 1.0, 120).set(voice_mode=2, glide_time=60)
             .fx("comp", mode="OTT", depth=0.4))
    P.append(Preset("Growl Machine", "Bass", ["growl", "dubstep", "fm", "aggressive"], "FM growl table swept by LFO, OTT and fold.")
             .osc("a", "FM Growl", octave=-1, warp="Bend +", warp_amount=0.3, unison=2, detune=0.08)
             .filt("LP 24", 1800, 0.45, drive=0.4)
             .lfo(2, div="1/8").mod("LFO 2", "osc_a_wt_pos", 0.8).mod("LFO 2", "filter_cutoff", 0.25)
             .mod("Macro 1", "osc_a_warp_amount", 0.6)
             .env(1, 1, 200, 1.0, 60).set(voice_mode=1)
             .fx("dist", model="Fold", drive=0.35, mix=0.6).fx("comp", mode="OTT", depth=0.7))
    P.append(Preset("Acid Line", "Bass", ["acid", "303", "squelch", "mono"], "Ladder squelch with accent on velocity.")
             .osc("a", wt_pos=0.667, octave=-1)
             .filt("Ladder 24", 280, 0.72, drive=0.35, keytrack=0.4)
             .env(2, 0, 220, 0.0, 150).mod("Env 2", "filter_cutoff", 0.45).mod("Velocity", "filter_cutoff", 0.15)
             .env(1, 1, 300, 0.6, 50).set(voice_mode=2, glide_time=70, glide_mode=1)
             .fx("dist", model="Diode", drive=0.3, mix=0.5).fx("delay", div="1/8 D", feedback=0.3, mix=0.15))
    P.append(Preset("Wobble Unit", "Bass", ["wobble", "dubstep", "lfo", "sync"], "Tempo-synced filter wobble.")
             .osc("a", "Sync Saw", wt_pos=0.3, octave=-1, unison=3, detune=0.12)
             .set(sub_on=1, sub_level=0.6)
             .filt("LP 24", 200, 0.5, drive=0.2)
             .lfo(2, div="1/8").mod("LFO 2", "filter_cutoff", 0.55)
             .mod("Macro 1", "lfo2_rate", 0.5)
             .env(1, 1, 300, 1.0, 80).set(voice_mode=1)
             .fx("comp", mode="OTT", depth=0.5))
    P.append(Preset("Punch Bass", "Bass", ["punchy", "house", "pluck"], "Short filter envelope, tight and round.")
             .osc("a", wt_pos=0.8, octave=-1).set(sub_on=1, sub_shape=1, sub_level=0.5)
             .filt("LP 24", 150, 0.25)
             .env(2, 0, 160, 0.1, 100, decay=-0.8).mod("Env 2", "filter_cutoff", 0.5)
             .env(1, 0, 400, 0.7, 60)
             .fx("comp", threshold=-14, ratio=4, attack=10, release=80, makeup=3))
    P.append(Preset("Square Thump", "Bass", ["square", "retro", "8bit"], "Hollow square bass with a pitch drop.")
             .osc("a", "PWM", wt_pos=0.0, octave=-1)
             .env(3, 0, 60, 0.0, 30).mod("Env 3", "osc_a_coarse", 0.08)
             .env(1, 0, 350, 0.5, 60)
             .filt("LP 12", 2400, 0.1))
    # ------------------------------------------------------------------ Lead (6)
    P.append(Preset("Supersaw Lead", "Lead", ["supersaw", "trance", "wide", "unison"], "Classic 16-voice saw stack.")
             .osc("a", wt_pos=0.667, unison=9, detune=0.3, blend=0.8, spread=1.0)
             .osc("b", wt_pos=0.667, octave=1, unison=5, detune=0.2, level=0.4)
             .filt("LP 12", 9000, 0.15).env(1, 5, 500, 0.85, 350)
             .fx("chorus", mix=0.25).fx("delay", div="1/8 D", feedback=0.35, mix=0.2)
             .fx("reverb", size=0.6, decay=2.5, mix=0.2))
    P.append(Preset("Sync Scream", "Lead", ["sync", "aggressive", "rock"], "Hard sync swept by an envelope.")
             .osc("a", wt_pos=0.667, warp="Sync", warp_amount=0.2, unison=2, detune=0.06)
             .env(2, 0, 600, 0.3, 300).mod("Env 2", "osc_a_warp_amount", 0.6)
             .mod("Mod Wheel", "osc_a_warp_amount", 0.4)
             .filt("LP 24", 6000, 0.2, drive=0.3).env(1, 2, 400, 0.9, 200).set(voice_mode=2, glide_time=50)
             .fx("dist", model="Tube", drive=0.4, mix=0.7).fx("delay", div="1/4", feedback=0.3, mix=0.18))
    P.append(Preset("Soft Square Lead", "Lead", ["square", "soft", "vintage"], "Mellow square with vibrato on the wheel.")
             .osc("a", wt_pos=1.0).filt("LP 12", 2200, 0.2, keytrack=0.5)
             .lfo(1, rate=5.5).mod("LFO 1", "osc_a_fine", 0.08, aux="Mod Wheel", bipolar=True)
             .env(1, 20, 600, 0.8, 250).set(voice_mode=2, glide_time=80)
             .fx("chorus", mix=0.3).fx("reverb", size=0.5, decay=1.8, mix=0.18))
    P.append(Preset("FM Bell Lead", "Lead", ["fm", "bell", "bright"], "Osc B frequency-modulates osc A.")
             .osc("a", wt_pos=0.0, warp="FM", warp_amount=0.35)
             .osc("b", wt_pos=0.0, octave=1, semi=7, level=0.0, to_filter=0)
             .env(2, 0, 900, 0.1, 400).mod("Env 2", "osc_a_warp_amount", 0.35)
             .env(1, 1, 1400, 0.4, 600)
             .fx("delay", div="1/4 D", feedback=0.35, mix=0.2).fx("reverb", size=0.7, decay=3, mix=0.25))
    P.append(Preset("Formant Talker", "Lead", ["formant", "vocal", "talking"], "Vowel table scanned by LFO and wheel.")
             .osc("a", "Formant", wt_pos=0.2, unison=3, detune=0.1)
             .lfo(1, div="1/4").mod("LFO 1", "osc_a_wt_pos", 0.5).mod("Mod Wheel", "osc_a_wt_pos", 0.4)
             .filt("BP 12", 1500, 0.3, mix=0.5).env(1, 5, 400, 0.9, 200)
             .fx("chorus", mix=0.2).fx("reverb", size=0.4, decay=1.5, mix=0.15))
    P.append(Preset("Mono Glide", "Lead", ["mono", "glide", "portamento"], "Legato saw lead with long glide.")
             .osc("a", wt_pos=0.667, unison=3, detune=0.12)
             .osc("b", wt_pos=1.0, octave=-1, level=0.4)
             .filt("Ladder 24", 3500, 0.3, keytrack=0.6).env(1, 2, 500, 0.9, 180)
             .set(voice_mode=2, glide_time=180, glide_mode=1)
             .fx("delay", div="1/8 D", feedback=0.4, mix=0.2))
    # ------------------------------------------------------------------ Pad (6)
    P.append(Preset("Warm Analog Pad", "Pad", ["warm", "analog", "lush"], "Slow saw pad with chorus and reverb.")
             .osc("a", wt_pos=0.667, unison=6, detune=0.2, spread=1.0)
             .osc("b", wt_pos=0.9, semi=-12, unison=4, detune=0.15, level=0.4)
             .filt("LP 24", 1400, 0.15, keytrack=0.3)
             .lfo(1, rate=0.15, mode="Free").mod("LFO 1", "filter_cutoff", 0.1, bipolar=True)
             .env(1, 900, 2000, 0.85, 1800, attack=0.3)
             .fx("chorus", mix=0.4).fx("reverb", size=0.8, decay=5, mix=0.35))
    P.append(Preset("Glass Choir", "Pad", ["airy", "vocal", "bright"], "Formant and harmonic layers in a big room.")
             .osc("a", "Formant", wt_pos=0.6, unison=5, detune=0.15)
             .osc("b", "Harmonic Sweep", wt_pos=0.4, octave=1, unison=3, level=0.35)
             .lfo(2, rate=0.08, mode="Free").mod("LFO 2", "osc_a_wt_pos", 0.3, bipolar=True)
             .env(1, 1200, 2000, 0.9, 2500)
             .fx("eq", high_gain=3, high_freq=8000).fx("reverb", size=1.0, decay=8, mix=0.45, damping=0.2))
    P.append(Preset("Evolving Spectra", "Pad", ["evolving", "spectral", "cinematic", "motion"], "Slow table scans with random start.")
             .osc("a", "Spectral", wt_pos=0.0, unison=4, detune=0.12)
             .osc("b", "Wavefold", wt_pos=0.0, level=0.4, unison=2)
             .lfo(1, rate=0.05, mode="Free").lfo(3, rate=0.11, mode="Free")
             .mod("LFO 1", "osc_a_wt_pos", 1.0).mod("LFO 3", "osc_b_wt_pos", 0.7)
             .mod("Random", "osc_a_pan", 0.6, bipolar=True)
             .filt("LP 12", 5000, 0.1).env(1, 1500, 2000, 1.0, 3000)
             .fx("phaser", rate=0.1, mix=0.5).fx("reverb", size=0.9, decay=7, mix=0.4))
    P.append(Preset("Dark Drone", "Pad", ["dark", "drone", "ambient"], "Brown noise bed and a low ladder.")
             .osc("a", wt_pos=0.667, octave=-1, unison=5, detune=0.35)
             .set(noise_on=1, noise_type=2, noise_level=0.25)
             .filt("Ladder 24", 400, 0.55, drive=0.4)
             .lfo(1, rate=0.07, mode="Free").mod("LFO 1", "filter_cutoff", 0.15, bipolar=True)
             .env(1, 2500, 3000, 1.0, 4000)
             .fx("flanger", rate=0.05, mix=0.3).fx("reverb", size=1.0, decay=12, mix=0.5))
    P.append(Preset("Organ Wash", "Pad", ["organ", "wash", "soft"], "Drawbar organ table, slow attack and rotary chorus.")
             .osc("a", "Organ", wt_pos=0.5, unison=2, detune=0.05)
             .env(1, 400, 1500, 1.0, 1200)
             .fx("chorus", rate=4.5, depth=0.3, mix=0.4).fx("reverb", size=0.7, decay=3.5, mix=0.3))
    P.append(Preset("PWM Strings", "Pad", ["strings", "pwm", "vintage"], "Pulse-width modulated ensemble.")
             .osc("a", "PWM", wt_pos=0.3, unison=4, detune=0.15)
             .lfo(1, rate=0.4, mode="Free").mod("LFO 1", "osc_a_wt_pos", 0.4, bipolar=True)
             .filt("LP 12", 3200, 0.1, keytrack=0.4).env(1, 500, 1500, 0.9, 900)
             .fx("chorus", mix=0.5).fx("reverb", size=0.7, decay=3, mix=0.3))
    # ------------------------------------------------------------------ Pluck (5)
    P.append(Preset("Clean Pluck", "Pluck", ["pluck", "clean", "pop"], "Velocity-sensitive filtered saw pluck.")
             .osc("a", wt_pos=0.667, unison=3, detune=0.1)
             .filt("LP 24", 300, 0.2).env(2, 0, 280, 0.0, 200, decay=-0.8)
             .mod("Env 2", "filter_cutoff", 0.5).mod("Velocity", "filter_cutoff", 0.15)
             .env(1, 0, 500, 0.0, 300)
             .fx("delay", div="1/8 D", feedback=0.35, mix=0.2).fx("reverb", size=0.5, decay=2, mix=0.2))
    P.append(Preset("Digital Pluck", "Pluck", ["digital", "bright", "edm"], "Digital table, quantize warp.")
             .osc("a", "Digital", wt_pos=0.4, warp="Quantize", warp_amount=0.3)
             .env(2, 0, 200, 0.0, 150).mod("Env 2", "osc_a_wt_pos", 0.5)
             .env(1, 0, 350, 0.0, 200)
             .fx("delay", div="1/16 D", feedback=0.3, mix=0.2).fx("reverb", size=0.4, decay=1.5, mix=0.15))
    P.append(Preset("Wavefold Pluck", "Pluck", ["wavefold", "west coast", "organic"], "Fold amount follows the envelope.")
             .osc("a", "Wavefold", wt_pos=0.0)
             .env(2, 0, 300, 0.0, 200).mod("Env 2", "osc_a_wt_pos", 0.7).mod("Velocity", "osc_a_wt_pos", 0.2)
             .env(1, 0, 600, 0.0, 300)
             .fx("reverb", size=0.5, decay=2, mix=0.2))
    P.append(Preset("Mallet Tone", "Pluck", ["mallet", "marimba", "sine"], "Sine with FM transient, wood-like.")
             .osc("a", wt_pos=0.0, warp="FM", warp_amount=0.0)
             .osc("b", wt_pos=0.0, octave=2, semi=7, level=0.0, to_filter=0)
             .env(2, 0, 60, 0.0, 50).mod("Env 2", "osc_a_warp_amount", 0.5)
             .env(1, 0, 700, 0.0, 400, decay=-0.8)
             .fx("reverb", size=0.4, decay=1.6, mix=0.2))
    P.append(Preset("Ping Pong Pluck", "Pluck", ["delay", "stereo", "rhythmic"], "Short square pluck into a ping-pong delay.")
             .osc("a", wt_pos=1.0).filt("LP 12", 600, 0.3).env(2, 0, 150, 0.0, 100)
             .mod("Env 2", "filter_cutoff", 0.45)
             .env(1, 0, 250, 0.0, 120)
             .fx("delay", div="1/8", feedback=0.5, pingpong=1, mix=0.35).fx("reverb", size=0.4, decay=1.5, mix=0.15))
    # ------------------------------------------------------------------ Keys (2)
    P.append(Preset("Soft Keys", "Keys", ["keys", "electric", "soft"], "Tine-like sine/triangle keys with tremolo.")
             .osc("a", wt_pos=0.15).osc("b", wt_pos=0.0, octave=1, level=0.25)
             .env(1, 2, 1800, 0.2, 500, decay=-0.7)
             .mod("Velocity", "osc_a_wt_pos", 0.25)
             .lfo(1, rate=4.0, mode="Free").mod("LFO 1", "osc_a_level", 0.15, aux="Mod Wheel")
             .fx("chorus", mix=0.25).fx("reverb", size=0.5, decay=2, mix=0.18))
    P.append(Preset("Organ Drawbars", "Keys", ["organ", "drawbar", "rock"], "Percussive organ with drive.")
             .osc("a", "Organ", wt_pos=0.8).env(1, 1, 200, 1.0, 60)
             .fx("dist", model="Tube", drive=0.2, mix=0.5).fx("chorus", rate=5.0, depth=0.25, mix=0.35))
    # ------------------------------------------------------------------ FX (4)
    P.append(Preset("Riser Noise", "FX", ["riser", "noise", "build"], "Hold a note: noise and saws rise over 8 s.")
             .osc("a", wt_pos=0.667, unison=8, detune=0.4)
             .set(noise_on=1, noise_type=0, noise_level=0.6)
             .filt("BP 12", 300, 0.4)
             .env(2, 8000, 100, 1.0, 500, attack=0.4).mod("Env 2", "filter_cutoff", 0.6).mod("Env 2", "osc_a_coarse", 0.12)
             .env(1, 3000, 100, 1.0, 800)
             .fx("phaser", rate=0.5, mix=0.5).fx("reverb", size=0.9, decay=5, mix=0.35))
    P.append(Preset("Laser Zap", "FX", ["zap", "laser", "sci-fi"], "Fast pitch drop with FM.")
             .osc("a", wt_pos=0.667, warp="FM", warp_amount=0.3, coarse=24)
             .osc("b", wt_pos=0.0, octave=1, level=0.0, to_filter=0)
             .env(3, 0, 250, 0.0, 100).mod("Env 3", "osc_a_coarse", -0.4)
             .env(1, 0, 300, 0.0, 120)
             .fx("delay", div="1/16", feedback=0.4, mix=0.25))
    P.append(Preset("Crackle Field", "FX", ["vinyl", "texture", "lofi"], "Crackle noise and bitcrushed tones.")
             .osc("a", "Digital", wt_pos=0.6, level=0.4)
             .set(noise_on=1, noise_type=3, noise_level=0.5, noise_to_filter=0)
             .env(1, 300, 1000, 1.0, 1500)
             .fx("dist", model="Crush", drive=0.6, mix=0.5).fx("reverb", size=0.6, decay=3, mix=0.3))
    P.append(Preset("Downlifter", "FX", ["downlifter", "sweep", "transition"], "Falling sweep on every note.")
             .osc("a", "Harmonic Sweep", wt_pos=1.0, unison=6, detune=0.3)
             .set(noise_on=1, noise_type=1, noise_level=0.3)
             .filt("LP 24", 8000, 0.3)
             .env(2, 0, 3000, 0.0, 300, decay=0.2).mod("Env 2", "osc_a_coarse", 0.2).mod("Env 2", "filter_cutoff", 0.3)
             .env(1, 0, 3500, 0.0, 500)
             .fx("flanger", rate=0.3, mix=0.4).fx("reverb", size=0.9, decay=6, mix=0.4))
    return P


def main():
    check_lists_against_sources()
    presets = bank()
    names = [p.name for p in presets]
    assert len(names) == len(set(names)), "duplicate preset names"
    OUT.mkdir(parents=True, exist_ok=True)
    for old in OUT.glob("*.json"):
        old.unlink()
    for i, p in enumerate(presets):
        slug = re.sub(r"[^a-z0-9]+", "_", p.name.lower()).strip("_")
        path = OUT / f"{i + 1:02d}_{slug}.json"
        path.write_text(json.dumps(p.json(), indent=2) + "\n")
    print(f"wrote {len(presets)} presets to {OUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
