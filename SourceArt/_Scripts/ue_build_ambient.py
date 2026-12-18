# -*- coding: utf-8 -*-
"""
FIH2 - Matériaux des particules d'ambiance (US-52, US-53), Unreal 5.8, Python éditeur.

Crée ou reconstruit :
  /Game/Material/Ambient/M_AmbientParticle  particules en suspension (unlit, translucide).
      Paramètres pilotés par UEcosystemFeedbackSubsystem : Color (vecteur), Opacity (scalaire).
  /Game/Material/Ambient/M_AmbientBubble    bulles d'O2 des fucus (translucide, bord lumineux par Fresnel).

Les deux sont utilisés sur des InstancedStaticMeshComponent (drapeau ISM obligatoire).
Lancement : depuis l'éditeur (Outils > Exécuter un script Python) ou en ligne de commande :
  UnrealEditor-Cmd.exe FIH2.uproject -run=pythonscript -script="<chemin>/ue_build_ambient.py"
"""
import os
import sys

import unreal

sys.path.append(os.path.dirname(os.path.abspath(__file__)))
from ue_build_materials import G, material, finish_material, set_flags  # noqa: E402

AMBIENT = "/Game/Material/Ambient"


def build_particle():
    m = material(AMBIENT + "/M_AmbientParticle")
    set_flags(m, ism=True, blend=unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g = G(m)
    color = g.vector("Color", (0.8, 0.9, 1.0, 0.25), "Ambient")   # PARTICULES_COULEUR_* (piloté par le code)
    opacity = g.scalar("Opacity", 0.25, group="Ambient")          # alpha de PARTICULES_COULEUR_*
    # Bord adouci : une sphère pleine paraît « dure » ; le Fresnel inversé estompe son contour.
    fres = g.e(unreal.MaterialExpressionFresnel, -700)
    fres.set_editor_property("exponent", 1.5)
    soft = g.e(unreal.MaterialExpressionOneMinus, -500)
    unreal.MaterialEditingLibrary.connect_material_expressions(fres, "", soft, "")
    g.out(color, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.binop(unreal.MaterialExpressionMultiply, opacity, soft), unreal.MaterialProperty.MP_OPACITY)
    finish_material(m)
    return m


def build_bubble():
    m = material(AMBIENT + "/M_AmbientBubble")
    set_flags(m, ism=True, blend=unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g = G(m)
    color = g.vector("Color", (0.85, 0.95, 1.0, 1.0), "Ambient")  # BULLES_COULEUR
    core = g.scalar("CoreOpacity", 0.08, group="Ambient")          # BULLES_OPACITE_CENTRE [0–0,3]
    rim = g.scalar("RimOpacity", 0.85, group="Ambient")            # BULLES_OPACITE_BORD [0,3–1]
    glow = g.scalar("Glow", 1.5, group="Ambient")                  # BULLES_ECLAT [0,5–4]
    fres = g.e(unreal.MaterialExpressionFresnel, -700)
    fres.set_editor_property("exponent", 2.5)
    alpha = g.lerp(core, rim, fres)
    g.out(g.binop(unreal.MaterialExpressionMultiply, g.binop(unreal.MaterialExpressionMultiply, color, glow), alpha),
          unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(alpha, unreal.MaterialProperty.MP_OPACITY)
    finish_material(m)
    return m


def run():
    out = dict(M_AmbientParticle=build_particle(), M_AmbientBubble=build_bubble())
    print("OK", sorted(out))
    return out


run()
