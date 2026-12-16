# -*- coding: utf-8 -*-
"""
FIH2 - Matériaux des meshes low poly (Unreal 5.8, Python éditeur).

Crée ou reconstruit :
  /Game/Material/Functions/MF_FishSwim, MF_FucusSway, MF_EggEmbryoIdle  (WPO partagés)
  /Game/Material/M_Fish_Master, M_Fucus_Master, M_PaletteTint, M_FishEgg_Shell,
  M_FishEgg_Embryo, M_FishEgg_Oil, M_FucusVesicle, M_HungerXRay
  /Game/Material/Instances/MI_*
et ajoute le WPO choisi par Custom Primitive Data à M_SelectionOverlay, pour que la
surbrillance suive les meshes animés.

Amplitudes en cm du mesh importé (échelles d'import : voir SourceArt/README_Meshes.md).
Custom Primitive Data (CPD) - un seul jeu d'index pour tout le projet :
  0 SwimPhase   phase de nage (déjà posée par AFish)
  1 SwimAmount  0 = idle, 1 = nage          | œuf : IdleAmount (1 = l'embryon bouge)
  2 Struggle    0..1, poisson tenu          | œuf : Dead (coque opaque)
  3 Famine      0..1, teinte rouge          | (vésicule : Rot passe par une MID, plus par le CPD)
  4 Highlight   0..1, émissif
  5 WPOType     0 aucun, 1 poisson, 2 fucus, 3 embryon (lu par M_SelectionOverlay)
  6 AnimEnabled 1 animé, 0 figé (aperçu d'inventaire : l'objet tenu reste inanimé)
Index à garder alignés sur Source/FIH2/Public/System/MaterialAnimParams.h.
Les valeurs par défaut des paramètres rendent l'objet vivant même sans code.
"""
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
AT = unreal.AssetToolsHelpers.get_asset_tools()
PALETTE = "/Game/Meshs/Shared/T_FIH2_Palette"
FN = "/Game/Material/Functions"
MAT = "/Game/Material"
MI = "/Game/Material/Instances"
TAU = "6.2831853"

CPD = dict(SwimPhase=0, SwimAmount=1, Struggle=2, Famine=3, Highlight=4, WPOType=5, AnimEnabled=6)

# --------------------------------------------------------------------------
# Code HLSL des WPO (espace local du mesh, en cm du mesh ; converti en monde
# ensuite, donc l'échelle de l'acteur est prise en compte).
# --------------------------------------------------------------------------
FISH_HLSL = """
float m = saturate(VC.r);
float g = saturate(VC.g);
// Deux oscillateurs à fréquence FIXE dont on mélange les amplitudes. Faire varier la fréquence d'un seul
// sinus (lerp(IdleFreq, SwimFreq, Swim)) fait sauter sa phase de T x delta-fréquence à chaque changement de
// Swim (piloté par AFish toutes les 0,1 s) : saut d'autant plus grand que la partie dure, d'où la saccade.
// Ondulation de TOUT le corps (comme l'ancien M_Fish) : l'amplitude part de HeadSway à la tête et croît
// jusqu'à 1 à la queue (BodyMaskPow = 1 : croissance linéaire ; 2 = l'ancien m*m, qui ne bougeait que la queue).
float body = lerp(HeadSway, 1.0, pow(m, BodyMaskPow));
float yIdle = IdleAmp * sin(T * IdleFreq * %(tau)s + Phase - m * WaveK);
float ySwim = SwimAmp * sin(T * SwimFreq * %(tau)s + Phase - m * WaveK);
float y  = body * lerp(yIdle, ySwim, Swim);
float ts = T * StruggleFreq * %(tau)s + Phase;
float n  = sin(ts * 1.7 + 1.3) * 0.5 + sin(ts * 2.9) * 0.3;
float ys = StruggleAmp * (m * m * sin(ts - m * WaveK) + 0.35 * n * m)
         - HeadTwist * (1.0 - m) * (1.0 - m) * sin(ts + 1.0);
y = lerp(y, ys, Struggle);
y += g * FinAmp * sin(T * FinFreq * %(tau)s + Phase * 2.0) * (1.0 - 0.5 * Struggle);
float z = BobAmp * (1.0 - Swim) * (1.0 - Struggle) * sin(T * 0.4 * %(tau)s + Phase);
return float3(0.0, y, z);
""" % dict(tau=TAU)

FUCUS_HLSL = """
float m  = pow(saturate(VC.r), Stiffness);
float ph = VC.g * %(tau)s + dot(ObjPos.xy, float2(0.0031, 0.0047));
float t  = T * Freq * %(tau)s;
float x  = sin(t + ph) + 0.35 * sin(t * 2.3 + ph * 1.7);
float y  = cos(t * 0.8 + ph * 1.3) * 0.6;
float gust = 1.0 + Gust * sin(T * 0.13 * %(tau)s + ObjPos.x * 0.001);
return float3(x, y, 0.0) * Amp * m * gust;
""" % dict(tau=TAU)

EMBRYO_HLSL = """
float a = %(tau)s * T / max(RotPeriod, 0.01);
float c = cos(a);
float s = sin(a);
float2 r = float2(LP.x * c - LP.y * s, LP.x * s + LP.y * c);
float3 o = float3(r - LP.xy, 0.0);
o.z += BobAmp * sin(%(tau)s * T / max(BobPeriod, 0.01));
return o * Idle;
""" % dict(tau=TAU)

SELECT_HLSL = """
float k = round(Type);
return Fish * (k == 1.0) + Fucus * (k == 2.0) + Embryo * (k == 3.0);
"""


# --------------------------------------------------------------------------
# Aides
# --------------------------------------------------------------------------
def material(path):
    if EAL.does_asset_exist(path):
        m = unreal.load_asset(path)
        MEL.delete_all_material_expressions(m)
        return m
    folder, name = path.rsplit("/", 1)
    return AT.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def mfunction(path):
    if EAL.does_asset_exist(path):
        f = unreal.load_asset(path)
        MEL.delete_all_material_expressions_in_function(f)
        if MEL.get_num_material_expressions_in_function(f) == 0:
            return f
        # Certains nœuds résistent à la suppression et s'accumulent d'une génération à l'autre : d'anciens
        # paramètres du même nom masquent alors les nouvelles valeurs par défaut. On recrée la fonction ; les
        # matériaux qui l'appellent doivent être reconstruits ensuite (run() et build_fish_master le font).
        EAL.delete_asset(path)
    folder, name = path.rsplit("/", 1)
    return AT.create_asset(name, folder, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())


class G:
    """Petit constructeur de graphe (matériau ou fonction)."""

    def __init__(self, owner):
        self.o = owner
        self.fn = isinstance(owner, unreal.MaterialFunction)
        self.y = 0

    def e(self, cls, x=-600, y=None):
        if y is None:
            y = self.y
            self.y += 140
        if self.fn:
            return MEL.create_material_expression_in_function(self.o, cls, x, y)
        return MEL.create_material_expression(self.o, cls, x, y)

    def scalar(self, name, default, cpd=None, group="FIH2"):
        p = self.e(unreal.MaterialExpressionScalarParameter, -1100)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        p.set_editor_property("group", group)
        if cpd is not None:
            p.set_editor_property("use_custom_primitive_data", True)
            p.set_editor_property("primitive_data_index", cpd)
        return p

    def vector(self, name, rgba, group="FIH2"):
        p = self.e(unreal.MaterialExpressionVectorParameter, -1100)
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", unreal.LinearColor(*rgba))
        p.set_editor_property("group", group)
        return p

    def palette(self):
        t = self.e(unreal.MaterialExpressionTextureSampleParameter2D, -1100)
        t.set_editor_property("parameter_name", "Palette")
        t.set_editor_property("texture", unreal.load_asset(PALETTE))
        t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        return t

    def custom(self, code, inputs, out=unreal.CustomMaterialOutputType.CMOT_FLOAT3, desc="WPO"):
        c = self.e(unreal.MaterialExpressionCustom, -500)
        c.set_editor_property("code", code)
        c.set_editor_property("output_type", out)
        c.set_editor_property("description", desc)
        ins = []
        for n, _ in inputs:
            ci = unreal.CustomInput()
            ci.set_editor_property("input_name", n)
            ins.append(ci)
        c.set_editor_property("inputs", ins)
        for n, (src, pin) in inputs:
            ok = MEL.connect_material_expressions(src, pin, c, n)
            if not ok:
                raise RuntimeError("connexion %s -> %s échouée" % (pin, n))
        return c

    def anim_gate(self, src):
        """Multiplie le WPO par AnimEnabled (CPD 6) : 0 fige l'objet tenu depuis l'inventaire."""
        en = self.scalar("AnimEnabled", 1.0, CPD["AnimEnabled"], "Anim")
        return self.binop(unreal.MaterialExpressionMultiply, src, en)

    def local_to_world(self, src):
        t = self.e(unreal.MaterialExpressionTransform, -250)
        t.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
        t.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        MEL.connect_material_expressions(src, "", t, "")
        return t

    def call(self, func):
        c = self.e(unreal.MaterialExpressionMaterialFunctionCall, -400)
        c.set_editor_property("material_function", func)
        return c

    def binop(self, cls, a, b, apin="", bpin=""):
        n = self.e(cls, -300)
        MEL.connect_material_expressions(a, apin, n, "A")
        MEL.connect_material_expressions(b, bpin, n, "B")
        return n

    def lerp(self, a, b, alpha, apin="", bpin="", alphapin=""):
        n = self.e(unreal.MaterialExpressionLinearInterpolate, -300)
        MEL.connect_material_expressions(a, apin, n, "A")
        MEL.connect_material_expressions(b, bpin, n, "B")
        MEL.connect_material_expressions(alpha, alphapin, n, "Alpha")
        return n

    def out(self, src, prop, pin=""):
        if not MEL.connect_material_property(src, pin, prop):
            raise RuntimeError("propriété %s non connectée" % prop)

    def fn_output(self, src, name="WPO"):
        o = self.e(unreal.MaterialExpressionFunctionOutput, 0)
        o.set_editor_property("output_name", name)
        MEL.connect_material_expressions(src, "", o, "")


def finish_material(m):
    MEL.layout_material_expressions(m)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


def finish_function(f):
    MEL.layout_material_function_expressions(f)
    MEL.update_material_function(f)
    EAL.save_loaded_asset(f)


def set_flags(m, ism=True, two_sided=False, blend=None, gc=False):
    m.set_editor_property("used_with_instanced_static_meshes", ism)
    # Fragments d'une GeometryCollection : sans ce drapeau, ils sont rendus avec le matériau par défaut (damier).
    m.set_editor_property("used_with_geometry_collections", gc)
    m.set_editor_property("two_sided", two_sided)
    if blend is not None:
        m.set_editor_property("blend_mode", blend)


# --------------------------------------------------------------------------
# Fonctions WPO
# --------------------------------------------------------------------------
def build_mf_fish():
    f = mfunction(FN + "/MF_FishSwim")
    f.set_editor_property("description", "Nage, idle et se débat du poisson (WPO). Masques : VertexColor R = tête->queue, G = nageoires. CPD 0-2.")
    g = G(f)
    vc = g.e(unreal.MaterialExpressionVertexColor, -1100)
    t = g.e(unreal.MaterialExpressionTime, -1100)
    p = {n: g.scalar(n, d, CPD.get(n), "Fish|Anim") for n, d in [
        ("SwimPhase", 0.0), ("SwimAmount", 1.0), ("Struggle", 0.0),
        ("IdleAmp", 4.0), ("SwimAmp", 8.0), ("StruggleAmp", 13.0), ("HeadTwist", 3.0),
        ("HeadSway", 0.2), ("BodyMaskPow", 1.0),
        ("IdleFreq", 0.6), ("SwimFreq", 1.6), ("StruggleFreq", 5.5), ("WaveK", 4.5),
        ("FinAmp", 1.7), ("FinFreq", 3.0), ("BobAmp", 1.5)]}
    c = g.custom(FISH_HLSL, [("VC", (vc, "")), ("T", (t, "")), ("Phase", (p["SwimPhase"], "")),
                             ("Swim", (p["SwimAmount"], "")), ("Struggle", (p["Struggle"], ""))]
                 + [(n, (p[n], "")) for n in ("IdleAmp", "SwimAmp", "StruggleAmp", "HeadTwist", "HeadSway",
                                              "BodyMaskPow", "IdleFreq",
                                              "SwimFreq", "StruggleFreq", "WaveK", "FinAmp", "FinFreq", "BobAmp")])
    g.fn_output(g.local_to_world(g.anim_gate(c)))
    finish_function(f)
    return f


def build_mf_fucus():
    f = mfunction(FN + "/MF_FucusSway")
    f.set_editor_property("description", "Ondulation du fucus (WPO). VertexColor R = crampon->pointes, G = phase par fronde.")
    g = G(f)
    vc = g.e(unreal.MaterialExpressionVertexColor, -1100)
    t = g.e(unreal.MaterialExpressionTime, -1100)
    op = g.e(unreal.MaterialExpressionObjectPositionWS, -1100)
    p = {n: g.scalar(n, d, None, "Fucus|Anim") for n, d in [
        ("SwayAmp", 6.0), ("SwayFreq", 0.25), ("SwayStiffness", 1.5), ("SwayGust", 0.35)]}
    c = g.custom(FUCUS_HLSL, [("VC", (vc, "")), ("T", (t, "")), ("ObjPos", (op, "")),
                              ("Amp", (p["SwayAmp"], "")), ("Freq", (p["SwayFreq"], "")),
                              ("Stiffness", (p["SwayStiffness"], "")), ("Gust", (p["SwayGust"], ""))])
    g.fn_output(g.local_to_world(g.anim_gate(c)))
    finish_function(f)
    return f


def build_mf_embryo():
    f = mfunction(FN + "/MF_EggEmbryoIdle")
    f.set_editor_property("description", "Idle de l'embryon : monte, descend et tourne sur son pivot (WPO). CPD 1 = IdleAmount.")
    g = G(f)
    lp = g.e(unreal.MaterialExpressionLocalPosition, -1100)
    t = g.e(unreal.MaterialExpressionTime, -1100)
    p = {n: g.scalar(n, d, CPD["SwimAmount"] if n == "IdleAmount" else None, "Egg|Anim") for n, d in [
        ("IdleAmount", 1.0), ("BobAmp", 5.0), ("BobPeriod", 2.5), ("RotPeriod", 7.0)]}
    c = g.custom(EMBRYO_HLSL, [("LP", (lp, "")), ("T", (t, "")), ("Idle", (p["IdleAmount"], "")),
                               ("BobAmp", (p["BobAmp"], "")), ("BobPeriod", (p["BobPeriod"], "")),
                               ("RotPeriod", (p["RotPeriod"], ""))])
    g.fn_output(g.local_to_world(g.anim_gate(c)))
    finish_function(f)
    return f


# --------------------------------------------------------------------------
# Matériaux maîtres
# --------------------------------------------------------------------------
def emissive_highlight(g, base_rgb):
    hl = g.scalar("Highlight", 0.0, CPD["Highlight"], "Highlight")
    hc = g.vector("HighlightColor", (1.0, 0.85, 0.4, 1.0), "Highlight")
    hi = g.scalar("HighlightIntensity", 2.0, None, "Highlight")
    e = g.binop(unreal.MaterialExpressionMultiply, g.binop(unreal.MaterialExpressionMultiply, hc, hl), hi)
    g.out(e, unreal.MaterialProperty.MP_EMISSIVE_COLOR)


def build_fish_master(mf):
    m = material(MAT + "/M_Fish_Master")
    set_flags(m)
    g = G(m)
    pal = g.palette()
    fam = g.scalar("Famine", 0.0, CPD["Famine"], "Famine")
    famc = g.vector("FamineTint", (1.0, 0.32, 0.28, 1.0), "Famine")
    fams = g.scalar("FamineStrength", 0.8, None, "Famine")
    tinted = g.binop(unreal.MaterialExpressionMultiply, pal, famc, "RGB", "")
    alpha = g.binop(unreal.MaterialExpressionMultiply, fam, fams)
    base = g.lerp(pal, tinted, alpha, "RGB")
    g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.scalar("Roughness", 0.45, None, "Surface"), unreal.MaterialProperty.MP_ROUGHNESS)
    emissive_highlight(g, base)
    g.out(g.call(mf), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET, "WPO")
    finish_material(m)
    return m


def build_fucus_master(mf):
    m = material(MAT + "/M_Fucus_Master")
    set_flags(m, two_sided=True)
    g = G(m)
    pal = g.palette()
    vc = g.e(unreal.MaterialExpressionVertexColor, -1100)
    tip = g.vector("TipTint", (1.18, 1.12, 0.95, 1.0), "Fucus")
    grad = g.lerp(pal, g.binop(unreal.MaterialExpressionMultiply, pal, tip, "RGB", ""), vc, "RGB", "", "R")
    fam = g.scalar("Famine", 0.0, CPD["Famine"], "Famine")
    dead = g.vector("DyingTint", (0.55, 0.42, 0.3, 1.0), "Famine")
    base = g.lerp(grad, g.binop(unreal.MaterialExpressionMultiply, grad, dead), fam)
    g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.scalar("Roughness", 0.6, None, "Surface"), unreal.MaterialProperty.MP_ROUGHNESS)
    emissive_highlight(g, base)
    g.out(g.call(mf), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET, "WPO")
    finish_material(m)
    return m


def build_palette_tint():
    """Pierres et grains : palette x couleur de vertex x teinte."""
    m = material(MAT + "/M_PaletteTint")
    set_flags(m)
    g = G(m)
    pal = g.palette()
    vc = g.e(unreal.MaterialExpressionVertexColor, -1100)
    tint = g.vector("Tint", (1.0, 1.0, 1.0, 1.0), "Surface")
    base = g.binop(unreal.MaterialExpressionMultiply, g.binop(unreal.MaterialExpressionMultiply, pal, vc, "RGB", ""), tint)
    g.out(base, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(g.scalar("Roughness", 0.85, None, "Surface"), unreal.MaterialProperty.MP_ROUGHNESS)
    emissive_highlight(g, base)
    finish_material(m)
    return m


def build_simple(name, roughness, extra=None, blend=None, two_sided=False, gc=False):
    m = material(MAT + "/" + name)
    set_flags(m, blend=blend, two_sided=two_sided, gc=gc)
    g = G(m)
    pal = g.palette()
    base = pal
    if extra:
        base = extra(g, pal)
    g.out(base, unreal.MaterialProperty.MP_BASE_COLOR, "RGB" if base is pal else "")
    g.out(g.scalar("Roughness", roughness, None, "Surface"), unreal.MaterialProperty.MP_ROUGHNESS)
    emissive_highlight(g, base)
    return m, g


def _srgb_to_linear(hex_rgb):
    """Couleur de palette sRGB (#rrggbb) -> valeur linéaire d'un paramètre vectoriel."""
    def ch(v):
        v /= 255.0
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return tuple(ch(int(hex_rgb[i:i + 2], 16)) for i in (1, 3, 5)) + (1.0,)


VESICLE_COLOR = "#b08c2c"   # case « vesicle » de la palette (fih2_meshgen.py)


def build_vesicle():
    def rot(g, pal):
        # Couleur UNIE, pas la palette : les faces internes créées par la fracture (GC_FucusVesicle) ont des UV
        # quelconques, et les fragments montraient des rayures d'autres cases de la palette.
        base = g.vector("VesicleColor", _srgb_to_linear(VESICLE_COLOR), "Vesicle")
        # Rot : scalaire classique, piloté par une MID (AFood::UpdateDecayVisual) sur le fruit et ses fragments.
        r = g.scalar("Rot", 0.0, None, "Rot")
        rc = g.vector("RotTint", (0.45, 0.33, 0.2, 1.0), "Rot")
        return g.lerp(base, g.binop(unreal.MaterialExpressionMultiply, base, rc, "RGB", ""), r, "RGB")
    m, g = build_simple("M_FucusVesicle", 0.3, rot, gc=True)
    finish_material(m)
    return m


def build_egg(mf_embryo):
    # Coque translucide ; Dead (CPD 2) la rend opaque et blanche.
    m = material(MAT + "/M_FishEgg_Shell")
    set_flags(m, blend=unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    g = G(m)
    pal = g.palette()
    dead = g.scalar("Dead", 0.0, CPD["Struggle"], "Egg")
    dc = g.vector("DeadColor", (0.86, 0.85, 0.8, 1.0), "Egg")
    g.out(g.lerp(pal, dc, dead, "RGB"), unreal.MaterialProperty.MP_BASE_COLOR)
    op = g.scalar("ShellOpacity", 0.3, None, "Egg")
    one = g.e(unreal.MaterialExpressionConstant, -1100)
    one.set_editor_property("r", 1.0)
    g.out(g.lerp(op, one, dead), unreal.MaterialProperty.MP_OPACITY)
    g.out(g.scalar("Roughness", 0.1, None, "Surface"), unreal.MaterialProperty.MP_ROUGHNESS)
    finish_material(m)

    m2, g2 = build_simple("M_FishEgg_Embryo", 0.7)
    g2.out(g2.call(mf_embryo), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET, "WPO")
    finish_material(m2)

    m3, g3 = build_simple("M_FishEgg_Oil", 0.15)
    finish_material(m3)
    return m, m2, m3


HUNGER_BLINK_HLSL = """
// Clignotement 0..1 : sinus remis entre 0 et 1, durci par Sharp (1 = doux, 3 = flash bref).
float p = 0.5 + 0.5 * sin(T * Freq * %(tau)s);
return pow(p, Sharp);
""" % dict(tau=TAU)


def build_hunger_xray(mf_fish):
    """Overlay du poisson affamé (US-06) : rouge clignotant, sans test de profondeur, donc visible à travers
    les autres objets. Posé par AFish (HungerOverlayMaterial) ; rejoue la nage (MF_FishSwim, CPD du poisson)."""
    m = material(MAT + "/M_HungerXRay")
    set_flags(m, ism=False, blend=unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("disable_depth_test", True)
    g = G(m)
    t = g.e(unreal.MaterialExpressionTime, -1100)
    freq = g.scalar("BlinkFreq", 1.5, group="Hunger")        # FAMINE_XRAY_FREQ [Hz] [0,5–4]
    sharp = g.scalar("BlinkSharpness", 2.0, group="Hunger")  # FAMINE_XRAY_DURETE [1–4]
    pulse = g.custom(HUNGER_BLINK_HLSL, [("T", (t, "")), ("Freq", (freq, "")), ("Sharp", (sharp, ""))],
                     out=unreal.CustomMaterialOutputType.CMOT_FLOAT1, desc="Blink")
    color = g.vector("Color", (1.0, 0.04, 0.02, 1.0), "Hunger")
    inten = g.scalar("Intensity", 4.0, group="Hunger")       # FAMINE_XRAY_INTENSITE [1–10]
    opmin = g.scalar("OpacityMin", 0.1, group="Hunger")      # FAMINE_XRAY_OPACITE_MIN [0–0,5]
    opmax = g.scalar("OpacityMax", 0.7, group="Hunger")      # FAMINE_XRAY_OPACITE_MAX [0,3–1]
    emis = g.binop(unreal.MaterialExpressionMultiply, g.binop(unreal.MaterialExpressionMultiply, color, inten), pulse)
    g.out(emis, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(g.lerp(opmin, opmax, pulse), unreal.MaterialProperty.MP_OPACITY)
    g.out(g.call(mf_fish), unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET, "WPO")
    finish_material(m)
    return m


def run_hunger_xray():
    """Construit seulement M_HungerXRay, sur le MF_FishSwim existant (sans tout reconstruire)."""
    return build_hunger_xray(unreal.load_asset(FN + "/MF_FishSwim"))


def patch_selection_overlay(mf_fish, mf_fucus, mf_embryo):
    """Ajoute à M_SelectionOverlay le WPO du mesh surligné (CPD 5 = WPOType)."""
    m = unreal.load_asset(MAT + "/M_SelectionOverlay")
    # Relançable : les nœuds ajoutés au passage précédent sont retirés (les fonctions reconstruites
    # ont de nouvelles sorties, les anciens liens ne tiennent plus), le reste du graphe est intact.
    # (Python n'énumère pas les nœuds : on part du nœud branché sur le WPO et de ses entrées encore liées.)
    sel = MEL.get_material_property_input_node(m, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if sel:
        for ex in MEL.get_inputs_for_material_expression(m, sel):
            if ex:
                MEL.delete_material_expression(m, ex)
        MEL.delete_material_expression(m, sel)
    g = G(m)
    g.y = 600
    typ = g.scalar("WPOType", 0.0, CPD["WPOType"], "Overlay")
    sel = g.custom(SELECT_HLSL, [("Type", (typ, "")), ("Fish", (g.call(mf_fish), "WPO")),
                                 ("Fucus", (g.call(mf_fucus), "WPO")), ("Embryo", (g.call(mf_embryo), "WPO"))],
                   desc="WPOSelect")
    g.out(sel, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)


def mi(name, parent, scalars=None, vectors=None):
    path = MI + "/" + name
    if EAL.does_asset_exist(path):
        inst = unreal.load_asset(path)
    else:
        inst = AT.create_asset(name, MI, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(inst, parent)
    for k, v in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(inst, k, v)
    for k, v in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(inst, k, unreal.LinearColor(*v))
    EAL.save_loaded_asset(inst)
    return inst


def run(patch_overlay=True):
    mf_fish, mf_fucus, mf_emb = build_mf_fish(), build_mf_fucus(), build_mf_embryo()
    fish = build_fish_master(mf_fish)
    fucus = build_fucus_master(mf_fucus)
    tint = build_palette_tint()
    ves = build_vesicle()
    shell, emb, oil = build_egg(mf_emb)
    build_hunger_xray(mf_fish)
    if patch_overlay:
        patch_selection_overlay(mf_fish, mf_fucus, mf_emb)
    out = dict(
        MI_Fish_DiplodusCervinus=mi("MI_Fish_DiplodusCervinus", fish),
        MI_Fish_DiplodusCervinus_Fry=mi("MI_Fish_DiplodusCervinus_Fry", fish,
                                        {"SwimAmp": 7.0, "SwimFreq": 2.2, "StruggleFreq": 7.0}),
        MI_Fish_DiplodusCervinus_Fins=mi("MI_Fish_DiplodusCervinus_Fins", fish, {"Roughness": 0.6}),
        MI_Fish_DiplodusCervinus_Fry_Fins=mi("MI_Fish_DiplodusCervinus_Fry_Fins", fish,
                                             {"SwimAmp": 7.0, "SwimFreq": 2.2, "StruggleFreq": 7.0, "Roughness": 0.6}),
        MI_Fucus=mi("MI_Fucus", fucus),
        MI_Fucus_Young=mi("MI_Fucus_Young", fucus, {"SwayAmp": 3.0, "SwayFreq": 0.35}),
        MI_Stone=mi("MI_Stone", tint),
        MI_SandGrain=mi("MI_SandGrain", tint, {"Roughness": 0.9}),
        MI_FucusVesicle=mi("MI_FucusVesicle", ves),
        MI_FishEgg_Shell=mi("MI_FishEgg_Shell", shell),
        MI_FishEgg_Embryo=mi("MI_FishEgg_Embryo", emb),
        MI_FishEgg_Oil=mi("MI_FishEgg_Oil", oil),
    )
    print("OK", sorted(out))
    return out


if __name__ == "__main__":
    run()
