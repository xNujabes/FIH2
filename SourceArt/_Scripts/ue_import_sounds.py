# -*- coding: utf-8 -*-
"""
FIH2 - Import des sons de base (US-27) dans Unreal (Python éditeur), relançable.

Sources : SourceArt/Audio/*.mp3 (sons temporaires). Chaque MP3 est converti en WAV 16 bits 44,1 kHz
(ffmpeg, dans Saved/AudioImport) puis importé dans /Game/Audio/Sounds. Le script règle ensuite la
SoundClass de chaque son (SC_Music ou SC_SFX, pour les curseurs de volume), la boucle de l'ambiance,
et remplit DA_SoundBank (référencée dans Project Settings > FIH2 > Audio > SoundBank).

Lancer depuis l'éditeur (Outils > Exécuter un script Python) ou en ligne de commande :
  UnrealEditor-Cmd.exe FIH2.uproject -run=pythonscript -script="<chemin>/ue_import_sounds.py"

Changer un son plus tard : remplacer le MP3 dans SourceArt/Audio et relancer, ou modifier DA_SoundBank à la main.
"""
import os
import shutil
import subprocess

import unreal

EAL = unreal.EditorAssetLibrary
PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT, "SourceArt", "Audio")
TMP = os.path.join(PROJECT, "Saved", "AudioImport")
DEST = "/Game/Audio/Sounds"
BANK_PATH = "/Game/Audio"
BANK_NAME = "DA_SoundBank"
SC_MUSIC = "/Game/Audio/SC_Music"
SC_SFX = "/Game/Audio/SC_SFX"

CUE = unreal.FIH2SoundCue

# fichier source, asset Unreal, classe de son, boucle, évènement, volume, hauteur, variation de hauteur
# Volumes et variations : valeurs de départ à régler à l'écoute (sons temporaires).
SOUNDS = [
    ("underwater-ambience-6201.mp3", "SW_Amb_Underwater", SC_MUSIC, True, CUE.AMBIENCE, 0.7, 1.0, 0.0),
    ("Bubbles.mp3", "SW_SFX_ObjectPlaced", SC_SFX, False, CUE.OBJECT_PLACED, 1.0, 1.0, 0.08),
    ("Click.mp3", "SW_UI_Click", SC_SFX, False, CUE.UI_CLICK, 0.8, 1.0, 0.0),
    ("Glitter.mp3", "SW_Stinger_Victory", SC_SFX, False, CUE.VICTORY, 1.0, 1.0, 0.0),
    ("error.mp3", "SW_Stinger_Defeat", SC_SFX, False, CUE.DEFEAT, 1.0, 1.0, 0.0),
    ("AbilityCastBubbles.mp3", "SW_SFX_VesicleBurst", SC_SFX, False, CUE.VESICLE_BURST, 0.8, 1.0, 0.1),
    ("BubblesTransi.mp3", "SW_UI_FreeModeUnlock", SC_SFX, False, CUE.FREE_MODE_UNLOCK, 1.0, 1.0, 0.0),
]


def to_wav(src_file, asset_name):
    """MP3 -> WAV 16 bits 44,1 kHz (format d'import le plus sûr). Sans ffmpeg : import direct du MP3."""
    src = os.path.join(SRC, src_file)
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        unreal.log_warning("ffmpeg introuvable : import direct de " + src_file)
        return src
    os.makedirs(TMP, exist_ok=True)
    dst = os.path.join(TMP, asset_name + ".wav")
    subprocess.run([ffmpeg, "-hide_banner", "-loglevel", "error", "-y", "-i", src,
                    "-ar", "44100", "-c:a", "pcm_s16le", dst], check=True)
    return dst


def import_sound(src_file, asset_name):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", to_wav(src_file, asset_name))
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", asset_name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    wave = EAL.load_asset(DEST + "/" + asset_name)
    if not wave:
        raise RuntimeError("Import échoué : " + src_file)
    return wave


def get_or_create_bank():
    path = BANK_PATH + "/" + BANK_NAME
    if EAL.does_asset_exist(path):
        return EAL.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.FIH2SoundBank)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(BANK_NAME, BANK_PATH, unreal.FIH2SoundBank, factory)


def main():
    cues = unreal.Map(CUE, unreal.FIH2SoundCueEntry)
    for src_file, asset_name, sound_class, looping, cue, volume, pitch, pitch_rand in SOUNDS:
        wave = import_sound(src_file, asset_name)
        wave.set_editor_property("sound_class_object", EAL.load_asset(sound_class))
        wave.set_editor_property("looping", looping)
        EAL.save_loaded_asset(wave)

        entry = unreal.FIH2SoundCueEntry()
        entry.set_editor_property("sound", wave)
        entry.set_editor_property("volume_multiplier", volume)
        entry.set_editor_property("pitch_multiplier", pitch)
        entry.set_editor_property("pitch_random_range", pitch_rand)
        entry.set_editor_property("play_when_paused", True)
        cues[cue] = entry
        unreal.log("Son importé : %s -> %s" % (src_file, asset_name))

    bank = get_or_create_bank()
    bank.set_editor_property("cues", cues)
    EAL.save_loaded_asset(bank)
    unreal.log("DA_SoundBank : %d évènements." % len(cues))


main()
