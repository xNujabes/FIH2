# -*- coding: utf-8 -*-
"""
FIH2 - Génération procédurale des meshes low poly (Blender 4.x / 5.x).

Chaque fonction build_*() repart d'un fichier vide, construit les objets,
sauvegarde le .blend dans SourceArt/<Dossier>/ et exporte un FBX par mesh.

Usage (console Python de Blender ou MCP) :
    FIH2_SOURCEART = r"C:\\...\\FIH2\\SourceArt"   # optionnel
    exec(open(r"...\\SourceArt\\_Scripts\\fih2_meshgen.py", encoding="utf-8").read())
    build_fucus()

Conventions (voir SourceArt/README_Meshes.md) :
- 1 unité Blender = 1 m ; export FBX en "FBX Units Scale" -> centimètres dans Unreal.
- Avant = +X, haut = +Z. Les objets sont exportés à l'origine.
- UV0 = palette partagée T_FIH2_Palette (8 x 8 cases) : chaque face pointe le
  centre d'une case de couleur unie. Filtre "Nearest" et pas de mips dans Unreal.
- Couleur de vertex "Col" (octets bruts, sans conversion) :
    poissons : R = 0 tête -> 1 bout de la queue, G = nageoires pectorales/dorsale ;
    fucus    : R = 0 crampon -> 1 pointes, G = phase aléatoire par fronde ;
    pierres, grains : RGB = teinte (vert d'algue à la base, ocre en haut).
- Flat shading partout (export des smoothing groups par face).
- Les paramètres de forme sont regroupés dans des dictionnaires en tête de
  chaque section : aucune valeur magique dans le code de construction.
"""
import bpy
import bmesh
import math
import os
import random
from mathutils import Vector, Matrix, noise

ROOT = globals().get("FIH2_SOURCEART", r"C:\Users\koris\GTECH\Sandbox\FIH2\SourceArt")
Z = Vector((0.0, 0.0, 1.0))

# --------------------------------------------------------------------------
# Palette partagée (sRGB). L'ordre fixe la case : ne pas réordonner, ajouter
# les nouvelles couleurs à la fin.
# --------------------------------------------------------------------------
PALETTE = [
    ("white", "#ffffff"),
    ("fucus_dark", "#4f4119"), ("fucus", "#8a7330"), ("fucus_tip", "#a68a38"),
    ("vesicle", "#b08c2c"), ("vesicle_stalk", "#8c7630"),
    ("sar_back", "#857e70"), ("sar_silver", "#b4b4ae"), ("sar_gold", "#c4b98e"),
    ("sar_belly", "#d8d4c4"), ("sar_bar", "#4b3c2e"), ("sar_fin", "#776a5c"),
    ("sar_lip", "#c4a09c"), ("eye_yellow", "#b89a3c"), ("eye_black", "#141410"),
    ("eye_white", "#d8d8cf"), ("fry_body", "#c2c8cc"), ("fry_belly", "#e0e2e2"),
    ("fry_bar", "#8e8682"), ("fry_fin", "#e4e0d4"), ("egg_shell", "#b4d8d4"),
    ("embryo", "#e6dcc4"), ("oil", "#dc9c1c"),
]
PAL_GRID = 8          # cases par côté
PAL_CELL = 8          # pixels par case
PAL_NAMES = [n for n, _ in PALETTE]
PALETTE_PATH = os.path.join(ROOT, "Shared", "T_FIH2_Palette.png")


def hex2rgb(h):
    return tuple(int(h[i:i + 2], 16) / 255.0 for i in (1, 3, 5))


def pal_uv(name):
    i = PAL_NAMES.index(name)
    return ((i % PAL_GRID + 0.5) / PAL_GRID, (i // PAL_GRID + 0.5) / PAL_GRID)


def write_palette():
    os.makedirs(os.path.dirname(PALETTE_PATH), exist_ok=True)
    size = PAL_GRID * PAL_CELL
    img = bpy.data.images.new("T_FIH2_Palette_tmp", size, size, alpha=False)
    px = [1.0] * (size * size * 4)
    for i, (_, hx) in enumerate(PALETTE):
        r, g, b = hex2rgb(hx)
        cx, cy = (i % PAL_GRID) * PAL_CELL, (i // PAL_GRID) * PAL_CELL
        for y in range(cy, cy + PAL_CELL):
            for x in range(cx, cx + PAL_CELL):
                o = (y * size + x) * 4
                px[o:o + 4] = [r, g, b, 1.0]
    img.pixels[:] = px
    img.filepath_raw = PALETTE_PATH
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def palette_image():
    img = bpy.data.images.load(PALETTE_PATH, check_existing=True)
    img.name = "T_FIH2_Palette"
    return img


# --------------------------------------------------------------------------
# Fichier, matériaux d'aperçu, export
# --------------------------------------------------------------------------
def new_file():
    bpy.ops.wm.read_homefile(use_empty=True)
    us = bpy.context.scene.unit_settings
    us.system = "METRIC"
    us.scale_length = 1.0


def _sock(node, ident, out=False):
    coll = node.outputs if out else node.inputs
    for s in coll:
        if s.identifier == ident:
            return s
    return coll[ident]


def preview_material(name, tint=False, alpha=1.0):
    """Matériau d'aperçu Blender (palette x vertex color si tint). Le nom est
    celui attendu dans Unreal ; le vrai matériau se fait dans l'éditeur."""
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = palette_image()
    tex.interpolation = "Closest"
    col_out = _sock(tex, "Color", out=True)
    if tint:
        va = nt.nodes.new("ShaderNodeVertexColor")
        va.layer_name = "Col"
        mix = nt.nodes.new("ShaderNodeMix")
        mix.data_type = "RGBA"
        mix.blend_type = "MULTIPLY"
        _sock(mix, "Factor_Float").default_value = 1.0
        nt.links.new(col_out, _sock(mix, "A_Color"))
        nt.links.new(_sock(va, "Color", out=True), _sock(mix, "B_Color"))
        col_out = _sock(mix, "Result_Color", out=True)
    nt.links.new(col_out, _sock(bsdf, "Base Color"))
    _sock(bsdf, "Roughness").default_value = 0.6
    if alpha < 1.0:
        _sock(bsdf, "Alpha").default_value = alpha
        try:
            m.surface_render_method = "BLENDED"
        except (AttributeError, TypeError):
            pass
    return m


def tri_count(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


def add_socket(parent, name, loc, size=0.02, up=None):
    """Socket Unreal (SOCKET_<nom>). up : direction de l'axe +Z du socket (orientation de l'objet attaché)."""
    e = bpy.data.objects.new("SOCKET_" + name, None)
    e.empty_display_type = "ARROWS"
    e.empty_display_size = size
    bpy.context.scene.collection.objects.link(e)
    e.parent = parent
    e.location = loc
    if up is not None:
        # L'export FBX (axis_up = Y) fait de l'axe Y local de l'empty l'axe +Z du socket dans Unreal.
        e.rotation_euler = Vector(up).normalized().to_track_quat("Y", "Z").to_euler()
    return e


def write_collision_box(path, half_x, half_y, z0, z1):
    """Boîte de collision simple (en m, repère du mesh) lue par ue_import_meshes.py. L'import FBX d'Unreal 5.8
    ne reprend pas les UCX_ enfants : la boîte passe donc par ce fichier à côté du FBX."""
    import json
    with open(path, "w", encoding="utf-8") as fh:
        json.dump({"center": [0.0, 0.0, (z0 + z1) * 0.5], "size": [2 * half_x, 2 * half_y, z1 - z0]}, fh, indent=1)


def export_fbx(ob, path):
    """Exporte un objet (et ses sockets enfants) placé à l'origine."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    keep = ob.location.copy()
    ob.location = (0.0, 0.0, 0.0)
    bpy.context.view_layer.update()
    sel = [ob] + list(ob.children)
    # Blender impose des noms uniques (SOCKET_Fruit_0.001...) : on rend
    # temporairement leur nom exact aux sockets de cet objet.
    renamed = {}
    for c in ob.children:
        base = c.name.split(".")[0]
        if c.name != base:
            other = bpy.data.objects.get(base)
            if other is not None:
                renamed[other] = other.name
                other.name = base + "_tmp_export"
            renamed[c] = c.name
            c.name = base
    for o in bpy.context.scene.objects:
        o.select_set(o in sel)
    bpy.context.view_layer.objects.active = ob
    with bpy.context.temp_override(selected_objects=sel, active_object=ob, object=ob):
        bpy.ops.export_scene.fbx(
            filepath=path, use_selection=True, object_types={"MESH", "EMPTY"},
            apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
            mesh_smooth_type="FACE", use_mesh_modifiers=True, add_leaf_bones=False,
            bake_anim=False, colors_type="SRGB", use_custom_props=False,
            axis_forward="-Z", axis_up="Y")
    ob.location = keep
    for o in sorted(renamed, key=lambda o: o not in ob.children):
        o.name = renamed[o]
    bpy.context.view_layer.update()


def save_blend(path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.wm.save_as_mainfile(filepath=path, compress=True, relative_remap=True)
    bak = path + "1"
    if os.path.exists(bak):
        os.remove(bak)


def report(obs):
    for o in obs:
        d = o.dimensions
        print("%-34s %5d tris  %.3f x %.3f x %.3f m" % (o.name, tri_count(o), d.x, d.y, d.z))


# --------------------------------------------------------------------------
# Constructeur de mesh : sommets, faces, case de palette, couleur de vertex
# --------------------------------------------------------------------------
class MB:
    def __init__(self):
        self.v, self.vc, self.f, self.fp, self.fm, self.fc = [], [], [], [], [], []

    def add_v(self, co, col=(0.0, 0.0, 0.0, 1.0)):
        self.v.append(Vector(co))
        self.vc.append(tuple(col))
        return len(self.v) - 1

    def add_f(self, idx, pal="white", mat=0, fcol=None):
        self.f.append(list(idx))
        self.fp.append(pal)
        self.fm.append(mat)
        self.fc.append(fcol)

    def add_f_out(self, idx, outward, pal="white", mat=0, fcol=None):
        """Ajoute une face en la retournant si sa normale ne suit pas `outward`."""
        n = Vector()
        pts = [self.v[i] for i in idx]
        for a, b in zip(pts, pts[1:] + pts[:1]):
            n += a.cross(b)
        if n.dot(outward) < 0:
            idx = list(reversed(idx))
        self.add_f(idx, pal, mat, fcol)

    def add_double(self, idx, pal, mat=0):
        """Face visible des deux côtés (nageoires) : sommets dupliqués, ordre inversé."""
        self.add_f(idx, pal, mat)
        dup = [self.add_v(self.v[i], self.vc[i]) for i in idx]
        self.add_f(list(reversed(dup)), pal, mat)

    def build(self, name, materials):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(v) for v in self.v], [], self.f)
        me.update()
        assert len(me.polygons) == len(self.f), "faces perdues"
        for m in materials:
            me.materials.append(m)
        uv = me.uv_layers.new(name="UVMap")
        col = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
        for p, pal, mi, fc in zip(me.polygons, self.fp, self.fm, self.fc):
            p.material_index = mi
            p.use_smooth = False
            u = pal_uv(pal)
            for li in p.loop_indices:
                uv.data[li].uv = u
                c = fc if fc is not None else self.vc[me.loops[li].vertex_index]
                col.data[li].color_srgb = c
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        return ob


def ring_pts(c, d, n, hw, ht, K):
    """Section elliptique de K points autour de l'axe d (sens direct autour de d)."""
    w = n.cross(d).normalized()
    n2 = d.cross(w).normalized()
    return [c + w * (hw * math.cos(2 * math.pi * k / K)) + n2 * (ht * math.sin(2 * math.pi * k / K))
            for k in range(K)]


def tube_faces(mb, rings, pals, mat=0):
    K = max(len(r) for r in rings)
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        for k in range(K):
            k2 = (k + 1) % K
            if len(a) == 1:
                idx = [a[0], b[k2], b[k]]
            elif len(b) == 1:
                idx = [a[k], a[k2], b[0]]
            else:
                idx = [a[k], a[k2], b[k2], b[k]]
            mb.add_f(idx, pals[i] if isinstance(pals, (list, tuple)) else pals, mat)


def lathe(mb, prof, K, pals, vcol, M=None, mat=0, phase=0.0):
    """Surface de révolution autour de Z local. prof = [(r, z)] parcouru du bas
    vers le haut par l'extérieur ; r = 0 -> pôle. Normales vers l'extérieur."""
    M = M or Matrix.Identity(4)
    rings = []
    for r, z in prof:
        if r <= 1e-9:
            p = M @ Vector((0.0, 0.0, z))
            rings.append([mb.add_v(p, vcol(p))])
        else:
            ids = []
            for k in range(K):
                a = 2 * math.pi * k / K + phase
                p = M @ Vector((r * math.cos(a), r * math.sin(a), z))
                ids.append(mb.add_v(p, vcol(p)))
            rings.append(ids)
    Kx = max(len(r) for r in rings)
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        for k in range(Kx):
            k2 = (k + 1) % Kx
            if len(a) == 1:
                idx = [a[0], b[k2], b[k]]
            elif len(b) == 1:
                idx = [a[k], a[k2], b[0]]
            else:
                idx = [a[k], a[k2], b[k2], b[k]]
            mb.add_f(idx, pals[i] if isinstance(pals, (list, tuple)) else pals, mat)
    return rings


def hull_bmesh(points, dissolve_deg=0.0):
    """Enveloppe convexe -> bmesh triangulé (facettes larges si dissolve_deg > 0)."""
    bm = bmesh.new()
    for p in points:
        bm.verts.new(p)
    res = bmesh.ops.convex_hull(bm, input=bm.verts[:])
    junk = list({g for g in res["geom_interior"] + res["geom_unused"] if isinstance(g, bmesh.types.BMVert)})
    if junk:
        bmesh.ops.delete(bm, geom=junk, context="VERTS")
    if dissolve_deg > 0:
        bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(dissolve_deg),
                                 verts=bm.verts[:], edges=bm.edges[:])
    bmesh.ops.triangulate(bm, faces=bm.faces[:], quad_method="BEAUTY", ngon_method="BEAUTY")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    return bm


def bm_into(mb, bm, pal_fn, fcol_fn=None, vcol_fn=None, mat=0):
    base = len(mb.v)
    bm.verts.index_update()
    for v in bm.verts:
        mb.add_v(v.co, vcol_fn(v.co) if vcol_fn else (1.0, 1.0, 1.0, 1.0))
    for f in bm.faces:
        mb.add_f([base + v.index for v in f.verts], pal_fn(f), mat,
                 fcol_fn(f) if fcol_fn else None)


def fib_sphere(N, rng, jitter):
    ga = math.pi * (3.0 - math.sqrt(5.0))
    out = []
    for i in range(N):
        z = 1.0 - 2.0 * (i + 0.5) / N
        r = math.sqrt(max(0.0, 1.0 - z * z))
        th = ga * i
        p = Vector((r * math.cos(th), r * math.sin(th), z))
        p += Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1))) * jitter
        out.append(p.normalized())
    return out


def lerp3(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def interp(ts, vals, t):
    if t <= ts[0]:
        return vals[0]
    for i in range(len(ts) - 1):
        if t <= ts[i + 1]:
            u = (t - ts[i]) / (ts[i + 1] - ts[i])
            return vals[i] + (vals[i + 1] - vals[i]) * u
    return vals[-1]


# ==========================================================================
# 1. FUCUS (SM_Fucus_A, _B, _C, SM_Fucus_Young)
# ==========================================================================
# Longueurs en fraction de la hauteur finale (le mesh est remis à l'échelle).
# Tige principale immobile (A, B, C) : porte les fruits ; seules les frondes ondulent.
FUCUS_RACHIS = dict(
    h=1.00,                       # sommet provisoire de la tige (unités "hauteur = 1") ; recalé ensuite par stem_over
    r_mult=1.4,                   # rayon de la tige / rayon du stipe (elle porte les fruits : bien visible)
    r_top=0.65,                   # rayon au sommet / rayon en haut du stipe
    rows=5,                       # anneaux de la tige au-dessus du stipe
    cap=0.8,                      # pointe du sommet, en rayons de tige
    # Frondes animées : elles partent toutes du BAS (stipe) et s'évasent autour de la tige fixe, sans la dépasser.
    frond_at=None,                # position de chaque fronde (-1 = pied du stipe, 0 = haut du stipe, 1 = sommet) ; None = réparties
    frond_lo=-0.8,                # si frond_at = None : position de la fronde la plus basse
    frond_hi=-0.1,                # si frond_at = None : position de la fronde la plus haute (< 0 : encore dans le stipe)
    frond_len=0.85,               # longueur des frondes / L0 de la variante
    stem_over=1.10,               # sommet de la tige fixe / point le plus haut des frondes (> 1 : la tige dépasse un peu)
    tilt_min=30.0,                # inclinaison minimale [°] d'une fronde par rapport à la tige (évasement)
    len_low=0.85,                 # longueur relative de la fronde la plus basse (1 pour la plus haute)
    socket_at=(0.80, 0.89, 0.97), # hauteurs des PIEDS des fruits Fruit_0..2 le long de la tige (en haut de la partie fixe)
    socket_tilt=35.0,             # inclinaison [°] du fruit au-dessus de l'horizontale (axe +Z du socket = vers l'extérieur)
    # Le socket est le CENTRE du fruit (BP_Food : Mesh à z = -50, pied du fruit à 50 cm sous l'origine, échelle
    # absolue MatureGrowthScale = 1) ; le kelp mûr est à l'échelle MatureScale (10, 10, 6) de BP_Kelp. Ces valeurs
    # servent à poser le pied du fruit mûr sur la surface de la tige. À changer avec BP_Food / BP_Kelp.
    fruit_foot_cm=50.0,           # distance centre -> pied du fruit mûr [cm, monde]
    kelp_scale_xy=10.0,           # BP_Kelp MatureScale X et Y
    kelp_scale_z=6.0,             # BP_Kelp MatureScale Z
    ue_units_per_m=200.0,         # 1 m Blender = 100 cm x IMPORT_SCALE 2 (ue_import_meshes.py)
    stem_box=True,                # écrit <mesh>.collision.json : collision SOLIDE limitée à la tige (frondes traversables)
    box_margin=1.0,               # demi-largeur de la boîte de collision, en rayons max de la tige
)
FUCUS_VARIANTS = {
    "SM_Fucus_A": dict(seed=11, height=0.50, fronds=3, tilts=(-30, 3, 28), depth=3, rows=4,
                       L0=0.30, hw0=0.050, ht0=0.009, lf=0.80, wf=0.86, fork=(20, 32),
                       up=0.22, wobble=0.05, twist=0.25, spur_p=0.55, spur_len=0.36,
                       stipe_h=0.09, stipe_r=0.014, hold_r=0.045, sockets=True, rachis=FUCUS_RACHIS),
    "SM_Fucus_B": dict(seed=27, height=0.48, fronds=4, tilts=(-26, -8, 10, 27), depth=3, rows=4,
                       L0=0.28, hw0=0.046, ht0=0.009, lf=0.80, wf=0.86, fork=(18, 30),
                       up=0.25, wobble=0.06, twist=0.28, spur_p=0.40, spur_len=0.34,
                       stipe_h=0.08, stipe_r=0.014, hold_r=0.045, sockets=True, rachis=FUCUS_RACHIS),
    "SM_Fucus_C": dict(seed=5, height=0.55, fronds=2, tilts=(-6, 7), depth=4, rows=3,
                       L0=0.22, hw0=0.022, ht0=0.0065, lf=0.82, wf=0.88, fork=(14, 26),
                       up=0.45, wobble=0.05, twist=0.45, spur_p=0.45, spur_len=0.30,
                       stipe_h=0.12, stipe_r=0.008, hold_r=0.035, sockets=True, rachis=FUCUS_RACHIS),
    "SM_Fucus_Young": dict(seed=3, height=0.18, fronds=1, tilts=(0,), depth=2, rows=3,
                           L0=0.40, hw0=0.080, ht0=0.015, lf=0.72, wf=0.85, fork=(26, 36),
                           up=0.20, wobble=0.04, twist=0.25, spur_p=0.5, spur_len=0.45,
                           stipe_h=0.20, stipe_r=0.022, hold_r=0.07, sockets=False),
}
FUCUS_SOCKETS = 3            # Fruit_0..2
FUCUS_SOCKET_MIN_GAP = 0.18  # écart mini entre sockets (fraction de la hauteur)


def _fucus_branch(F, p0, d, n, L, hw, ht, depth, dist, g, rows):
    mb, P, rng = F["mb"], F["P"], F["rng"]
    tip = depth == 0
    seg = L / rows
    c = p0.copy()
    dd = d.normalized()
    nn = (n - dd * n.dot(dd)).normalized()
    rings, frames = [], []
    for i in range(rows + 1):
        t = i / rows
        hwi, hti = hw * (1.0 - 0.18 * t), ht
        if tip and i == rows:
            hwi, hti = hw * 1.25, ht * 1.9      # pointe renflée (réceptacle)
        elif tip and i == rows - 1:
            hwi, hti = hw * 1.05, ht * 1.35
        rings.append([mb.add_v(p, (dist, g)) for p in ring_pts(c, dd, nn, hwi, hti, 4)])
        frames.append((c.copy(), dd.copy(), dist))
        if i < rows:
            c = c + dd * seg
            dist += seg
            dd = (dd + Z * (P["up"] * seg / L)).normalized()
            dd = (Matrix.Rotation(rng.uniform(-P["wobble"], P["wobble"]), 3, nn) @ dd).normalized()
            nn = (nn - dd * nn.dot(dd)).normalized()
    pals = ["fucus"] * rows
    if tip:
        pals[-1] = "fucus_tip"
    tube_faces(mb, rings, pals)
    end = c
    w = nn.cross(dd).normalized()
    if tip:
        hwe = hw * 1.25
        tl = hwe * 1.1
        TL = mb.add_v(end + w * hwe * 0.6 + dd * tl, (dist + tl, g))
        TR = mb.add_v(end - w * hwe * 0.6 + dd * tl, (dist + tl, g))
        N = mb.add_v(end + dd * tl * 0.35, (dist + tl * 0.35, g))
        b0, b1, b2, b3 = rings[-1]          # +w, +n, -w, -n
        for tri in ((b1, b0, TL), (b1, TL, N), (b1, N, TR), (b1, TR, b2)):
            mb.add_f_out(tri, nn, "fucus_tip")
        for tri in ((b3, b0, TL), (b3, TL, N), (b3, N, TR), (b3, TR, b2)):
            mb.add_f_out(tri, -nn, "fucus_tip")
        F["tips"].append(end + dd * tl * 0.6)
        return
    # Éperon latéral : petite branche courte, comme sur la fiche.
    if rng.random() < P["spur_p"]:
        k = rng.randint(1, rows - 1)
        cc, cd, cdist = frames[k]
        side = rng.choice((-1, 1))
        sd = Matrix.Rotation(side * math.radians(rng.uniform(35, 55)), 3, nn) @ cd
        _fucus_branch(F, cc - cd * seg * 0.1, sd, nn, L * P["spur_len"], hw * 0.62, ht * 0.9,
                      0, cdist, g, 2)
    # Dichotomie en Y.
    a = math.radians(rng.uniform(*P["fork"]))
    pair = [(1, 1.0), (-1, rng.uniform(0.8, 1.0))]
    rng.shuffle(pair)
    for sgn, f in pair:
        cd = (Matrix.Rotation(sgn * a, 3, nn) @ dd).normalized()
        cn = Matrix.Rotation(rng.uniform(-P["twist"], P["twist"]), 3, cd) @ nn
        start = end - dd * seg * 0.3 + w * (sgn * hw * 0.3)
        _fucus_branch(F, start, cd, cn, L * P["lf"] * f, hw * P["wf"], ht * 0.95, depth - 1,
                      dist - seg * 0.3, g, rows)


def make_fucus(name, P, mat):
    rng = random.Random(P["seed"])
    mb = MB()
    F = dict(mb=mb, P=P, rng=rng, tips=[])
    # Crampon (disque plat) et stipe, en unités "hauteur = 1".
    hr, sr, sh = P["hold_r"], P["stipe_r"], P["stipe_h"]
    prof = [(0.0, 0.0), (hr, 0.0), (hr * 0.85, hr * 0.22), (sr * 1.6, hr * 0.42), (sr * 0.95, hr * 0.5)]
    lathe(mb, prof, 7, "fucus_dark", lambda p: (0.0, 0.0))
    # Tige principale (rachis) : prolonge le stipe, couleur R = 0 sur toute sa hauteur -> aucune
    # ondulation (WPO de MF_FucusSway nul). Les fruits y sont accrochés et ne bougent donc pas.
    R = P.get("rachis")
    rings = []
    for i in range(4):
        zc = hr * 0.35 + (sh - hr * 0.35) * i / 3
        rr = sr * (1.0 - 0.15 * i / 3)
        stipe_col = (lambda p: (0.0, 0.0)) if R else (lambda p: (p.z, 0.0))
        rings.append([mb.add_v(p, stipe_col(p)) for p in ring_pts(Vector((0, 0, zc)), Z, Vector((1, 0, 0)), rr, rr, 6)])
    tube_faces(mb, rings, "fucus_dark")
    if R:
        r_base = sr * 0.85                                   # rayon du dernier anneau du stipe

        def rach_z(u):                                       # u : 0 = haut du stipe, 1 = sommet ; u < 0 : dans le stipe (-1 = pied)
            return sh * (1.0 + u) if u < 0.0 else sh + (H[0] - sh) * u

        def rach_r(u):
            return r_base * (1.0 + (R["r_mult"] - 1.0) * min(1.0, u * 4.0)) * (1.0 - (1.0 - R["r_top"]) * u)

        H = [R["h"]]                                         # sommet courant de la tige (recalé après les frondes)
        nv_stem = len(mb.v)                                  # premiers sommets de la tige au-dessus du stipe
        rach = [rings[-1]]
        for j in range(1, R["rows"] + 1):
            u = j / R["rows"]
            rach.append([mb.add_v(p, (0.0, 0.0)) for p in
                         ring_pts(Vector((0, 0, rach_z(u))), Z, Vector((1, 0, 0)), rach_r(u), rach_r(u), 6)])
        rach.append([mb.add_v(Vector((0, 0, R["h"] + rach_r(1.0) * R["cap"])), (0.0, 0.0))])
        tube_faces(mb, rach, "fucus_dark")
    # Frondes principales, chacune dans son plan (azimut différent).
    az0 = rng.uniform(0, math.pi)
    nfr = len(P["tilts"])
    frond_dirs = []                                          # azimuts où partent les frondes (pour y loger les fruits entre elles)
    nv_fronds = len(mb.v)                                    # premiers sommets des frondes (tout ce qui précède = crampon, stipe, tige)
    for i, tilt in enumerate(P["tilts"]):
        az = az0 + i * math.pi / max(1, P["fronds"]) + rng.uniform(-0.25, 0.25)
        n = Vector((math.cos(az), math.sin(az), 0.0))
        h = Z.cross(n).normalized()
        if R:
            # Frondes : toutes au bas de la tige (dans le stipe), évasées de part et d'autre de la tige fixe.
            t = i / max(1, nfr - 1)                          # 0 = fronde la plus basse, 1 = la plus haute
            u = R["frond_at"][i] if R.get("frond_at") else R["frond_lo"] + (R["frond_hi"] - R["frond_lo"]) * t
            side = 1.0 if tilt >= 0 else -1.0
            T = math.radians(side * max(abs(tilt), R["tilt_min"]) + rng.uniform(-4, 4))
            d = Z * math.cos(T) + h * math.sin(T)
            start = Vector((0, 0, rach_z(u))) + h * (rach_r(u) * 0.5 * math.sin(T))
            hd = h * (1.0 if T >= 0 else -1.0)
            frond_dirs.append(math.atan2(hd.y, hd.x))
            L = P["L0"] * R["frond_len"] * (R["len_low"] + (1.0 - R["len_low"]) * t)
            # Distance de départ 0 : le masque R repart de 0 à la jonction avec la tige.
            _fucus_branch(F, start, d, n, L, P["hw0"], P["ht0"], P["depth"], 0.0,
                          rng.random(), P["rows"])
        else:
            T = math.radians(tilt + rng.uniform(-4, 4))
            d = Z * math.cos(T) + h * math.sin(T)
            start = Vector((0, 0, sh * 0.85)) + h * (sr * 0.4 * math.sin(T))
            _fucus_branch(F, start, d, n, P["L0"], P["hw0"], P["ht0"], P["depth"], sh * 0.85,
                          rng.random(), P["rows"])
    if R:
        # Hauteur de la tige fixe calée sur les frondes : son sommet dépasse juste leur point le plus haut.
        top = R["h"] + rach_r(1.0) * R["cap"]
        zf = max((v.z for v in mb.v[nv_fronds:]), default=top)
        f = (zf * R["stem_over"] - sh) / (top - sh)
        mb.v[nv_stem:nv_fronds] = [Vector((v.x, v.y, sh + (v.z - sh) * f)) for v in mb.v[nv_stem:nv_fronds]]
        H[0] = sh + (R["h"] - sh) * f
    # Mise à l'échelle : hauteur finale, masques normalisés.
    s = P["height"] / max(v.z for v in mb.v)
    mb.v = [v * s for v in mb.v]
    dmax = max(c[0] for c in mb.vc)
    mb.vc = [(min(1.0, c[0] / dmax), c[1], 0.0, 1.0) for c in mb.vc]
    ob = mb.build(name, [mat])
    if P["sockets"] and R:
        # Fruits dans le tiers haut de la tige immobile, dans les azimuts les plus éloignés des frondes et des autres
        # fruits. Le pied du fruit mûr touche la surface de la tige ; le fruit pointe vers l'extérieur, incliné vers le haut.
        def ang_gap(a, b):
            return abs((a - b + math.pi) % (2.0 * math.pi) - math.pi)

        # Fruits répartis régulièrement autour de la tige ; la rotation d'ensemble les éloigne au mieux des frondes.
        n_fr = min(FUCUS_SOCKETS, len(R["socket_at"]))
        step = 2.0 * math.pi / max(1, n_fr)
        off = max((2.0 * math.pi * j / 72.0 for j in range(72)),
                  key=lambda o: min([ang_gap(o + k * step, x) for k in range(n_fr) for x in frond_dirs] or [math.pi]))
        tilt = math.radians(R["socket_tilt"])
        foot = R["fruit_foot_cm"] / R["ue_units_per_m"]   # cm (unités Unreal) -> m Blender, à diviser par l'échelle du kelp
        for k, u in enumerate(R["socket_at"][:FUCUS_SOCKETS]):
            a = off + k * step
            radial = Vector((math.cos(a), math.sin(a), 0.0))
            surf = rach_r(u) * s                              # rayon de la tige [m]
            centre = (radial * (surf + foot / R["kelp_scale_xy"] * math.cos(tilt))
                      + Vector((0, 0, rach_z(u) * s + foot / R["kelp_scale_z"] * math.sin(tilt))))
            add_socket(ob, "Fruit_%d" % k, centre, up=radial * math.cos(tilt) + Z * math.sin(tilt))
    if R and R.get("stem_box"):
        # Du crampon au sommet de la tige : les poissons butent sur la tige, pas sur les frondes.
        hw = max(sr, max(rach_r(j / 20.0) for j in range(21))) * R["box_margin"] * s
        write_collision_box(os.path.join(ROOT, "Fucus", name + ".collision.json"), hw, hw, 0.0,
                            (H[0] + rach_r(1.0) * R["cap"] * f) * s)
    if P["sockets"] and not R:
        tips = sorted((t * s for t in F["tips"]), key=lambda t: -t.z)
        chosen = []
        for t in tips:
            if all((t - c).length > FUCUS_SOCKET_MIN_GAP * P["height"] for c in chosen):
                chosen.append(t)
            if len(chosen) == FUCUS_SOCKETS:
                break
        for i, t in enumerate(chosen):
            add_socket(ob, "Fruit_%d" % i, t)
    return ob


def build_fucus(spacing=0.6):
    new_file()
    mat = preview_material("M_Fucus")
    obs = []
    for i, (name, P) in enumerate(FUCUS_VARIANTS.items()):
        ob = make_fucus(name, P, mat)
        ob.location.x = i * spacing
        obs.append(ob)
    save_blend(os.path.join(ROOT, "Fucus", "SM_Fucus.blend"))
    for ob in obs:
        export_fbx(ob, os.path.join(ROOT, "Fucus", ob.name + ".fbx"))
    report(obs)
    return obs


# ==========================================================================
# 2. VÉSICULE (SM_FucusVesicle, SM_FucusVesicle_Pair) - <= 200 triangles
# ==========================================================================
VESICLE = dict(diameter=0.02, K=9, oval=0.92)
# Profil (r, z) en fraction du diamètre, du pied de la tige au sommet.
VESICLE_PROFILE = [(0.0, 0.0), (0.07, 0.0), (0.05, 0.06), (0.045, 0.14), (0.10, 0.20),
                   (0.30, 0.28), (0.44, 0.40), (0.49, 0.55), (0.45, 0.71), (0.33, 0.85),
                   (0.17, 0.95), (0.0, 0.99)]
VESICLE_STALK_BANDS = 3
VESICLE_PAIR = dict(bulb_r=0.0085, K=8, spread=0.0080, bulb_z=0.0190, tilt_deg=10,
                    stem_h=0.006, stem_hw=0.0032, stem_ht=0.0014)


def _boolean_union(target, others):
    items = [i.identifier for i in bpy.types.BooleanModifier.bl_rna.properties["solver"].enum_items]
    solver = "MANIFOLD" if "MANIFOLD" in items else "EXACT"
    bpy.context.view_layer.objects.active = target
    for o in others:
        m = target.modifiers.new("U_" + o.name, "BOOLEAN")
        m.operation = "UNION"
        m.solver = solver
        m.object = o
        with bpy.context.temp_override(object=target, active_object=target):
            bpy.ops.object.modifier_apply(modifier=m.name)
        bpy.data.objects.remove(o)
    return solver


def build_vesicle():
    new_file()
    mat = preview_material("M_FucusVesicle")
    D, K = VESICLE["diameter"], VESICLE["K"]
    white = lambda p: (1.0, 1.0, 1.0, 1.0)
    # Simple : une seule surface de révolution, étanche.
    mb = MB()
    prof = [(r * D, z * D) for r, z in VESICLE_PROFILE]
    pals = ["vesicle_stalk"] * VESICLE_STALK_BANDS + ["vesicle"] * (len(prof) - 1 - VESICLE_STALK_BANDS)
    lathe(mb, prof, K, pals, white, M=Matrix.Diagonal((VESICLE["oval"], 1.0, 1.0, 1.0)))
    single = mb.build("SM_FucusVesicle", [mat])

    # Double : deux bulbes + tige fourchue, fusionnés en un volume fermé.
    P = VESICLE_PAIR
    r = P["bulb_r"]
    bprof = [(0.0, -r), (0.80 * r, -0.58 * r), (r, 0.08 * r), (0.62 * r, 0.80 * r), (0.0, r)]
    parts = []
    for sgn in (1, -1):
        mbb = MB()
        M = (Matrix.Translation((sgn * P["spread"], 0.0, P["bulb_z"]))
             @ Matrix.Rotation(math.radians(-sgn * P["tilt_deg"]), 4, "Y")
             @ Matrix.Diagonal((0.95, 1.0, 1.0, 1.0)))
        lathe(mbb, bprof, P["K"], "vesicle", white, M=M)
        parts.append(mbb.build("bulb_%d" % sgn, [mat]))
    # Tige plate (ruban fermé) puis deux bras vers le bas des bulbes.
    stalks = []
    segs = [(Vector((0, 0, 0)), Vector((0, 0, P["stem_h"])))]
    for sgn in (1, -1):
        tgt = Vector((sgn * (P["spread"] - 0.3 * r), 0.0, P["bulb_z"] - 0.7 * r))
        segs.append((Vector((0, 0, P["stem_h"] * 0.8)), tgt))
    for a, b in segs:
        mbs = MB()
        d = (b - a).normalized()
        ra = [mbs.add_v(p, (1, 1, 1, 1)) for p in ring_pts(a, d, Vector((0, 1, 0)), P["stem_hw"], P["stem_ht"], 4)]
        rb = [mbs.add_v(p, (1, 1, 1, 1)) for p in ring_pts(b, d, Vector((0, 1, 0)), P["stem_hw"] * 0.8, P["stem_ht"], 4)]
        tube_faces(mbs, [ra, rb], "vesicle_stalk")
        mbs.add_f_out(ra, -d, "vesicle_stalk")
        mbs.add_f_out(rb, d, "vesicle_stalk")
        stalks.append(mbs.build("stalk", [mat]))
    pair = parts[0]
    solver = _boolean_union(pair, parts[1:] + stalks)
    pair.name = pair.data.name = "SM_FucusVesicle_Pair"
    for p in pair.data.polygons:
        p.use_smooth = False
    single.location.x = -0.03
    pair.location.x = 0.03
    obs = [single, pair]
    save_blend(os.path.join(ROOT, "Vesicle", "SM_FucusVesicle.blend"))
    for ob in obs:
        export_fbx(ob, os.path.join(ROOT, "Vesicle", ob.name + ".fbx"))
    print("solver booléen :", solver)
    report(obs)
    return obs


# ==========================================================================
# 3. PIERRES (SM_Stone_01 à _05) - pivot en bas, teinte en vertex color
# ==========================================================================
STONE_COLORS = dict(grey=hex2rgb("#8c8c87"), ochre=hex2rgb("#a2814f"), algae=hex2rgb("#3d4a24"),
                    grey_var=0.07, ochre_top=0.55, ochre_noise=0.15, ochre_mix=0.55,
                    algae_height=0.28, algae_mix=0.85)
# Chaque pierre = liste de blocs (enveloppes convexes). size en m ; cut/top =
# plan de coupe bas/haut en fraction de la demi-hauteur ; dissolve = fusion des
# facettes quasi coplanaires (degrés).
STONES = {
    "SM_Stone_01": dict(seed=1, blocks=[dict(N=170, size=(0.55, 0.50, 0.48), jitter=0.05, amp=0.12, freq=1.4, cut=0.72, top=1.0, off=(0, 0, 0))], dissolve=2),
    "SM_Stone_02": dict(seed=2, blocks=[dict(N=60, size=(0.62, 0.46, 0.18), jitter=0.08, amp=0.18, freq=1.8, cut=0.55, top=0.55, off=(0, 0, 0)),
                                        dict(N=44, size=(0.44, 0.31, 0.12), jitter=0.08, amp=0.18, freq=2.0, cut=0.5, top=0.5, off=(-0.04, 0.03, 0.065))], dissolve=3),
    "SM_Stone_03": dict(seed=3, blocks=[dict(N=32, size=(0.36, 0.34, 0.40), jitter=0.45, amp=0.05, freq=1.0, cut=0.8, top=1.0, off=(-0.05, 0, 0)),
                                        dict(N=24, size=(0.22, 0.30, 0.26), jitter=0.45, amp=0.05, freq=1.0, cut=0.8, top=1.0, off=(0.15, 0.02, -0.035))], dissolve=2),
    "SM_Stone_04": dict(seed=4, blocks=[dict(N=60, size=(0.30, 0.22, 0.16), jitter=0.06, amp=0.06, freq=1.2, cut=0.7, top=1.0, off=(0, 0, 0))], dissolve=3),
    "SM_Stone_05": dict(seed=5, blocks=[dict(N=48, size=(0.18, 0.15, 0.11), jitter=0.06, amp=0.06, freq=1.2, cut=0.7, top=1.0, off=(0, 0, 0))], dissolve=3),
}


def _rock_points(B, rng, seed):
    sx, sy, sz = B["size"]
    so = Vector((seed * 1.7, seed * 3.1, seed * 5.3))
    pts = []
    for p in fib_sphere(B["N"], rng, B["jitter"]):
        k = 1.0 + B["amp"] * noise.noise(p * B["freq"] + so)
        q = Vector((p.x * sx / 2 * k, p.y * sy / 2 * k, p.z * sz / 2 * k))
        q.z = min(max(q.z, -sz / 2 * B["cut"]), sz / 2 * B["top"])
        pts.append(q + Vector(B["off"]))
    return pts


def _stone_face_color(f, zmin, zmax, rng, seed):
    C = STONE_COLORS
    c = f.calc_center_median()
    h = (c.z - zmin) / max(1e-6, zmax - zmin)
    v = 1.0 + rng.uniform(-C["grey_var"], C["grey_var"])
    col = tuple(min(1.0, x * v) for x in C["grey"])
    if h > C["ochre_top"] and noise.noise(c * 9.0 + Vector((seed, 0, 0))) > C["ochre_noise"]:
        col = lerp3(col, C["ochre"], C["ochre_mix"])
    if h < C["algae_height"] or f.normal.z < -0.5:
        t = 1.0 if f.normal.z < -0.5 else (C["algae_height"] - h) / C["algae_height"]
        col = lerp3(col, C["algae"], C["algae_mix"] * min(1.0, 0.35 + t))
    return col + (1.0,)


def build_stones(spacing=0.8):
    new_file()
    mat = preview_material("M_SeabedRock", tint=True)
    obs = []
    for i, (name, S) in enumerate(STONES.items()):
        rng = random.Random(S["seed"])
        bms = [hull_bmesh(_rock_points(B, rng, S["seed"] + j), S["dissolve"]) for j, B in enumerate(S["blocks"])]
        zmin = min(v.co.z for bm in bms for v in bm.verts)
        zmax = max(v.co.z for bm in bms for v in bm.verts)
        mb = MB()
        for bm in bms:
            for v in bm.verts:
                v.co.z -= zmin                     # pivot au bas de la pierre
            bm_into(mb, bm, lambda f: "white",
                    fcol_fn=lambda f: _stone_face_color(f, 0.0, zmax - zmin, rng, S["seed"]))
            bm.free()
        ob = mb.build(name, [mat])
        ob.location.x = i * spacing
        obs.append(ob)
    save_blend(os.path.join(ROOT, "Stones", "SM_Stones.blend"))
    for ob in obs:
        export_fbx(ob, os.path.join(ROOT, "Stones", ob.name + ".fbx"))
    report(obs)
    return obs


# ==========================================================================
# 7. GRAINS DE SABLE (SM_SandGrain_01 à _03) - 20 à 60 triangles, pivot centre
# ==========================================================================
SAND_GRAINS = {
    "SM_SandGrain_01": dict(seed=1, N=18, size=(0.012, 0.011, 0.009), jitter=0.10, color="#d6c6ae"),
    "SM_SandGrain_02": dict(seed=2, N=18, size=(0.014, 0.012, 0.0055), jitter=0.10, color="#d9b878"),
    "SM_SandGrain_03": dict(seed=3, N=12, size=(0.011, 0.010, 0.008), jitter=0.55, color="#b5b5b0"),
}
SAND_COLOR_VAR = 0.06


def build_sand(spacing=0.03):
    new_file()
    mat = preview_material("M_SandGrain", tint=True)
    obs = []
    for i, (name, S) in enumerate(SAND_GRAINS.items()):
        rng = random.Random(S["seed"])
        sx, sy, sz = S["size"]
        pts = [Vector((p.x * sx / 2, p.y * sy / 2, p.z * sz / 2)) for p in fib_sphere(S["N"], rng, S["jitter"])]
        bm = hull_bmesh(pts)
        base = hex2rgb(S["color"])
        mb = MB()
        bm_into(mb, bm, lambda f: "white",
                fcol_fn=lambda f: tuple(min(1.0, c * (1 + rng.uniform(-SAND_COLOR_VAR, SAND_COLOR_VAR))) for c in base) + (1.0,))
        bm.free()
        ob = mb.build(name, [mat])
        ob.location.x = i * spacing
        obs.append(ob)
    save_blend(os.path.join(ROOT, "Sand", "SM_SandGrains.blend"))
    for ob in obs:
        export_fbx(ob, os.path.join(ROOT, "Sand", ob.name + ".fbx"))
    report(obs)
    return obs


# ==========================================================================
# 6. ŒUF (SM_FishEgg_Shell, _Embryo, _Oil) - 300 à 500 triangles au total
# ==========================================================================
EGG = dict(radius=0.02, ico_subdiv=3,   # 3 -> 320 triangles
           embryo_arc_r=0.30, embryo_arc_deg=(95.0, 330.0), embryo_K=6,
           embryo_radii=(0.16, 0.165, 0.15, 0.13, 0.11, 0.09, 0.07, 0.05, 0.035, 0.02),
           oil_r=0.11, oil_pos=(0.34, -0.02, -0.08), oil_K=8)


def build_egg(spacing=0.06):
    new_file()
    R = EGG["radius"]
    m_shell = preview_material("M_FishEgg_Shell", alpha=0.35)
    m_emb = preview_material("M_FishEgg_Embryo")
    m_oil = preview_material("M_FishEgg_Oil")
    white = (1.0, 1.0, 1.0, 1.0)
    # Coque : icosphère, surface simple.
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=EGG["ico_subdiv"], radius=R)
    mb = MB()
    bm_into(mb, bm, lambda f: "egg_shell")
    bm.free()
    shell = mb.build("SM_FishEgg_Shell", [m_shell])
    # Embryon : tube courbé en C (tête plus grosse), pivot au centre de masse.
    mb = MB()
    radii = EGG["embryo_radii"]
    a0, a1 = (math.radians(a) for a in EGG["embryo_arc_deg"])
    ar = EGG["embryo_arc_r"] * R
    n = len(radii)
    ctr, tans = [], []
    for i in range(n):
        a = a0 + (a1 - a0) * i / (n - 1)
        ctr.append(Vector((ar * math.cos(a), 0.0, ar * math.sin(a))))
        tans.append(Vector((-math.sin(a), 0.0, math.cos(a))))
    w = [r * r for r in radii]
    com = sum((c * wi for c, wi in zip(ctr, w)), Vector()) / sum(w)
    rings = [[mb.add_v(ctr[0] - tans[0] * radii[0] * R * 0.9 - com, white)]]
    for c, t, r in zip(ctr, tans, radii):
        rings.append([mb.add_v(p - com, white) for p in ring_pts(c, t, Vector((0, 1, 0)), r * R, r * R, EGG["embryo_K"])])
    rings.append([mb.add_v(ctr[-1] + tans[-1] * radii[-1] * R * 1.5 - com, white)])
    tube_faces(mb, rings, "embryo")
    embryo = mb.build("SM_FishEgg_Embryo", [m_emb])
    # Gouttelette d'huile : pivot au centre de l'œuf (même repère que la coque).
    mb = MB()
    r = EGG["oil_r"] * R
    prof = [(0.0, -r), (0.7 * r, -0.7 * r), (r, 0.0), (0.7 * r, 0.7 * r), (0.0, r)]
    lathe(mb, prof, EGG["oil_K"], "oil", lambda p: white,
          M=Matrix.Translation(Vector(EGG["oil_pos"]) * R))
    oil = mb.build("SM_FishEgg_Oil", [m_oil])
    obs = [shell, embryo, oil]
    save_blend(os.path.join(ROOT, "Egg", "SM_FishEgg.blend"))
    for ob in obs:
        export_fbx(ob, os.path.join(ROOT, "Egg", ob.name + ".fbx"))
    report(obs)
    print("total œuf :", sum(tri_count(o) for o in obs))
    return obs


# ==========================================================================
# 4-5. POISSONS (SM_Fish_DiplodusCervinus, SM_Fish_DiplodusCervinus_Fry)
# ==========================================================================
# Toutes les longueurs en fraction de L (longueur totale, museau -> bout de la
# queue). Le corps est un loft de sections verticales (= boucles d'arêtes
# verticales pour la nage WPO) ; t = 0 au museau, 1 au pédoncule caudal.
# Bandes : lip / head / bar / light / ped (couleurs ci-dessous).
FISH_ADULT = dict(
    L=0.35, body=0.80, snout=0.02, K=30,
    t=[0, .035, .09, .16, .25, .32, .41, .48, .57, .64, .73, .80, .89, 1.0],
    aT=[.025, .055, .10, .15, .19, .205, .21, .202, .18, .15, .11, .08, .055, .045],
    aB=[.03, .05, .085, .12, .15, .165, .17, .162, .145, .12, .092, .07, .05, .04],
    b=[.018, .035, .05, .06, .066, .068, .067, .064, .058, .05, .04, .032, .025, .02],
    zc=[-.02, -.015, -.006, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    bands=["lip", "head", "head", "bar", "light", "bar", "light", "bar", "light", "bar", "light", "bar", "ped"],
    col=dict(lip="sar_lip", back="sar_back", flank="sar_gold", head="sar_silver", belly="sar_belly",
             bar="sar_bar", fin="sar_fin", eye=["sar_silver", "sar_silver", "eye_yellow", "eye_yellow", "eye_black"]),
    back_cos=0.6, belly_cos=-0.35, bar_cos=-0.6,
    eye=dict(t=0.115, z=0.055, r=0.031, K=8),
    dorsal=dict(t=[.2, .25, .3, .36, .42, .48, .54, .6, .66, .72, .78, .84, .87],
                h=[.03, .10, .12, .115, .11, .10, .095, .09, .095, .10, .09, .05, .0],
                spiny_until=0.6, serr=0.8, sweep=0.03),
    anal=dict(t=[.62, .66, .70, .75, .80, .84], h=[.03, .085, .08, .07, .055, .0], sweep=0.025),
    pectoral=dict(t=0.21, z=-0.05, base=0.035, length=0.17, out=0.04, drop=0.02),
    pelvic=dict(t=0.27, base=0.05, length=0.13, out=0.03, drop=0.09),
    caudal=dict(tip_z=0.17, notch=0.10, cols=3, rows=6),
)
FISH_FRY = dict(
    L=0.35, body=0.80, snout=0.02, K=14,
    t=[0, .03, .17, .30, .43, .56, .69, .83, 1.0],
    aT=[.03, .055, .12, .15, .16, .15, .12, .085, .05],
    aB=[.03, .05, .10, .13, .135, .125, .10, .07, .045],
    b=[.02, .035, .06, .068, .066, .06, .05, .035, .022],
    zc=[-.015, -.01, 0, 0, 0, 0, 0, 0, 0],
    bands=["lip", "head", "bar", "light", "bar", "light", "bar", "ped"],
    col=dict(lip="sar_lip", back="fry_body", flank="fry_body", head="fry_body", belly="fry_belly",
             bar="fry_bar", fin="fry_fin", eye=["fry_body", "eye_white", "eye_white", "eye_white", "eye_black"]),
    back_cos=0.6, belly_cos=-0.35, bar_cos=-0.4,
    eye=dict(t=0.12, z=0.035, r=0.042, K=8),
    dorsal=dict(t=[.28, .36, .44, .52, .60, .68, .76, .84, .87],
                h=[.03, .085, .08, .075, .07, .075, .07, .035, .0],
                spiny_until=0.55, serr=0.8, sweep=0.025),
    anal=dict(t=[.62, .68, .75, .81, .85], h=[.03, .07, .06, .04, .0], sweep=0.02),
    pectoral=dict(t=0.22, z=-0.04, base=0.035, length=0.15, out=0.04, drop=0.02),
    pelvic=dict(t=0.28, base=0.045, length=0.11, out=0.03, drop=0.08),
    caudal=dict(tip_z=0.15, notch=0.09, cols=2, rows=4),
)


def make_fish(name, S, m_body, m_fin):
    L, K = S["L"], S["K"]
    xsn, xtail = L / 2, -L / 2
    x_ped = xsn - S["body"] * L
    x0 = xsn - S["snout"] * L
    T = S["t"]
    C = S["col"]

    def x_of(t):
        return x0 - t * (x0 - x_ped)

    def R_of(x):
        return max(0.0, min(1.0, (xsn - x) / (xsn - xtail)))

    def col(p, g=0.0):
        return (R_of(p.x), g, 0.0, 1.0)

    def prof(key, t):
        return interp(T, S[key], t) * L

    mb = MB()
    # --- Corps : sections verticales -------------------------------------
    rings = [[mb.add_v(Vector((xsn, 0, S["zc"][0] * L)), col(Vector((xsn, 0, 0))))]]
    for i, t in enumerate(T):
        x = x_of(t)
        aT, aB, b, zc = S["aT"][i] * L, S["aB"][i] * L, S["b"][i] * L, S["zc"][i] * L
        ids = []
        for k in range(K):
            th = 2 * math.pi * k / K
            cz = math.cos(th)
            p = Vector((x, b * math.sin(th), zc + (aT if cz >= 0 else aB) * cz))
            ids.append(mb.add_v(p, col(p)))
        rings.append(ids)
    rings.append([mb.add_v(Vector((x_ped - 0.004 * L, 0, 0)), col(Vector((x_ped, 0, 0))))])

    def face_pal(band, k):
        cm = math.cos(2 * math.pi * (k + 0.5) / K)
        kind = "lip" if band < 0 else ("ped" if band >= len(S["bands"]) else S["bands"][band])
        if kind == "lip":
            return C["lip"]
        if kind == "bar" and cm > S["bar_cos"]:
            return C["bar"]
        if cm > S["back_cos"]:
            return C["back"]
        if cm < S["belly_cos"]:
            return C["belly"]
        return C["head"] if kind in ("head", "ped") else C["flank"]

    for i in range(len(rings) - 1):
        a, bb = rings[i], rings[i + 1]
        band = i - 1
        for k in range(K):
            k2 = (k + 1) % K
            if len(a) == 1:
                idx = [a[0], bb[k2], bb[k]]
            elif len(bb) == 1:
                idx = [a[k], a[k2], bb[0]]
            else:
                idx = [a[k], a[k2], bb[k2], bb[k]]
            mb.add_f(idx, face_pal(band, k), 0)

    # --- Yeux (disques en relief) ------------------------------------------
    E = S["eye"]
    er = E["r"] * L
    ex = x_of(E["t"])
    ez = prof("zc", E["t"]) + E["z"] * L
    aTe, be = prof("aT", E["t"]), prof("b", E["t"])
    ey = be * math.sqrt(max(0.0, 1.0 - ((ez - prof("zc", E["t"])) / aTe) ** 2)) - 0.1 * er
    eprof = [(0.0, -0.4 * er), (er, -0.1 * er), (0.95 * er, 0.12 * er), (0.6 * er, 0.28 * er),
             (0.35 * er, 0.33 * er), (0.0, 0.36 * er)]
    for sgn in (1, -1):
        M = Matrix.Translation((ex, sgn * ey, ez)) @ Matrix.Rotation(-sgn * math.pi / 2, 4, "X")
        lathe(mb, eprof, E["K"], C["eye"], lambda p: col(p), M=M)

    # --- Nageoires (plans à 2 faces) ---------------------------------------
    def strip(base, top, gb, gt, pal):
        bi = [mb.add_v(p, col(p, gb)) for p in base]
        ti = [mb.add_v(p, col(p, gt)) for p in top]
        for j in range(len(base) - 1):
            mb.add_double([bi[j], bi[j + 1], ti[j + 1], ti[j]], pal, 1)

    def top_z(t):
        return prof("zc", t) + prof("aT", t)

    def bot_z(t):
        return prof("zc", t) - prof("aB", t)

    D = S["dorsal"]
    base, top = [], []
    for j, (t, h) in enumerate(zip(D["t"], D["h"])):
        x = x_of(t)
        zb = top_z(t) - 0.006 * L
        f = D["serr"] if (t < D["spiny_until"] and j % 2 == 1) else 1.0
        base.append(Vector((x, 0, zb)))
        top.append(Vector((x - D["sweep"] * L, 0, zb + h * L * f)))
    strip(base, top, 0.0, 1.0, C["fin"])

    A = S["anal"]
    base, top = [], []
    for t, h in zip(A["t"], A["h"]):
        x = x_of(t)
        zb = bot_z(t) + 0.006 * L
        base.append(Vector((x, 0, zb)))
        top.append(Vector((x - A["sweep"] * L, 0, zb - h * L)))
    strip(top, base, 0.0, 0.0, C["fin"])

    PC = S["pectoral"]
    t = PC["t"]
    x, zc = x_of(t), prof("zc", t) + PC["z"] * L
    for sgn in (1, -1):
        y = sgn * prof("b", t) * 0.9
        bt = Vector((x, y, zc + PC["base"] * L / 2))
        bb_ = Vector((x, y, zc - PC["base"] * L / 2))
        tip = Vector((x - PC["length"] * L, y + sgn * PC["out"] * L, zc - PC["drop"] * L))
        mt, mbo = bt.lerp(tip, 0.5), bb_.lerp(tip, 0.5)
        ids = [mb.add_v(p, col(p, g)) for p, g in ((bt, 0.0), (bb_, 0.0), (mbo, 0.5), (mt, 0.5), (tip, 1.0))]
        mb.add_double([ids[0], ids[1], ids[2], ids[3]], C["fin"], 1)
        mb.add_double([ids[3], ids[2], ids[4]], C["fin"], 1)

    PV = S["pelvic"]
    t = PV["t"]
    x, zb = x_of(t), bot_z(t) + 0.01 * L
    for sgn in (1, -1):
        y = sgn * prof("b", t) * 0.35
        f0 = Vector((x, y, zb))
        f1 = Vector((x - PV["base"] * L, y, zb + 0.005 * L))
        tip = Vector((x - PV["length"] * L, y + sgn * PV["out"] * L, zb - PV["drop"] * L))
        ids = [mb.add_v(p, col(p)) for p in (f0, f1, tip)]
        mb.add_double(ids, C["fin"], 1)

    CA = S["caudal"]
    zt, zb_ = prof("aT", 1.0) * 0.9, prof("aB", 1.0) * 0.9
    grid = []
    for ci in range(CA["cols"] + 1):
        u = ci / CA["cols"]
        colv = []
        for ri in range(CA["rows"] + 1):
            v = -1.0 + 2.0 * ri / CA["rows"]
            ped = Vector((x_ped + 0.01 * L, 0, (zt if v > 0 else zb_) * v))
            out = Vector((xtail + (CA["notch"] * L) * (1 - abs(v)) * 1.0, 0, CA["tip_z"] * L * v))
            p = ped.lerp(out, u)
            colv.append(mb.add_v(p, col(p)))
        grid.append(colv)
    for ci in range(CA["cols"]):
        for ri in range(CA["rows"]):
            mb.add_double([grid[ci][ri], grid[ci][ri + 1], grid[ci + 1][ri + 1], grid[ci + 1][ri]], C["fin"], 1)

    # --- Pivot : centre de la boîte englobante ------------------------------
    lo = Vector((min(v.x for v in mb.v), min(v.y for v in mb.v), min(v.z for v in mb.v)))
    hi = Vector((max(v.x for v in mb.v), max(v.y for v in mb.v), max(v.z for v in mb.v)))
    ctr = (lo + hi) / 2
    ctr.x = 0.0
    mb.v = [v - ctr for v in mb.v]
    return mb.build(name, [m_body, m_fin])


def build_fish(spacing=0.5):
    new_file()
    m_body = preview_material("M_Fish")
    m_fin = preview_material("M_Fish_Fins")
    adult = make_fish("SM_Fish_DiplodusCervinus", FISH_ADULT, m_body, m_fin)
    fry = make_fish("SM_Fish_DiplodusCervinus_Fry", FISH_FRY, m_body, m_fin)
    fry.location.y = spacing
    obs = [adult, fry]
    save_blend(os.path.join(ROOT, "Fish", "SM_Fish_DiplodusCervinus.blend"))
    for ob in obs:
        export_fbx(ob, os.path.join(ROOT, "Fish", ob.name + ".fbx"))
    report(obs)
    return obs


# ==========================================================================
# 8. FOND PROLONGÉ (SM_SeabedOuter, dans SM_SeabedTank.blend)
# ==========================================================================
# Anneau de terrain soudé au bord de SM_SeabedTank (mêmes sommets au raccord),
# dans les mêmes unités que le fond existant. SM_SeabedTank n'est pas modifié :
# la zone de jeu, sa collision et le tag SupportSurface restent identiques.
SEABED_OUTER = dict(
    extent=360.0,        # distance ajoutée de chaque côté (unités du fond)
    spacing_growth=0.09, # pas du maillage = pas du bord + growth x distance au bord
    blend_rows=4,        # rangées de transition depuis la hauteur du bord
    rim_height=38.0,     # remontée douce vers l'horizon (cache la fin du fond)
    rim_power=1.8,
    detail_amp=5.0, detail_freq=1.0 / 45.0,    # ondulations du sable
    ridge_amp=22.0, ridge_freq=1.0 / 85.0,     # crêtes rocheuses basses
    rock_slope=0.86,     # normal.z sous ce seuil -> M_SeabedRock
    seed=7)


def _sq_param(x, y):
    """Position (0-1) le long du périmètre d'un carré centré, sens direct,
    départ au coin (+H, -H)."""
    H = max(abs(x), abs(y))
    if abs(x) >= abs(y):
        t = (y + H) if x > 0 else (4 * H + (H - y))
    else:
        t = (2 * H + (H - x)) if y > 0 else (6 * H + (x + H))
    return (t / (8 * H)) % 1.0


def _sq_point(t, H):
    s = (t % 1.0) * 8 * H
    if s < 2 * H:
        return H, s - H
    if s < 4 * H:
        return H - (s - 2 * H), H
    if s < 6 * H:
        return -H, H - (s - 4 * H)
    return -H + (s - 6 * H), -H


def _boundary_loop(bm):
    adj = {}
    for e in bm.edges:
        if e.is_boundary:
            a, b = e.verts
            adj.setdefault(a, []).append(b)
            adj.setdefault(b, []).append(a)
    start = next(iter(adj))
    loop, prev, cur = [start], None, start
    while True:
        nxt = next(v for v in adj[cur] if v is not prev)
        if nxt is start:
            break
        loop.append(nxt)
        prev, cur = cur, nxt
    area = sum(a.co.x * b.co.y - b.co.x * a.co.y for a, b in zip(loop, loop[1:] + loop[:1]))
    return loop if area > 0 else list(reversed(loop))


def build_seabed_outer():
    P = SEABED_OUTER
    path = os.path.join(ROOT, "Seabed", "SM_SeabedTank.blend")
    bpy.ops.wm.open_mainfile(filepath=path)
    old = bpy.data.objects.get("SM_SeabedOuter")
    if old is not None:
        bpy.data.objects.remove(old)
    tank = bpy.data.objects["SM_SeabedTank"]
    bm = bmesh.new()
    bm.from_mesh(tank.data)
    bm.transform(tank.matrix_world)
    loop = _boundary_loop(bm)
    p0 = [v.co.copy() for v in loop]
    bm.free()
    H0 = max(max(abs(p.x), abs(p.y)) for p in p0)
    zmean = sum(p.z for p in p0) / len(p0)
    so = Vector((P["seed"] * 13.1, P["seed"] * 7.7, 0.0))

    def field(x, y, u):
        q = Vector((x, y, 0.0))
        z = zmean + P["rim_height"] * u ** P["rim_power"]
        z += P["detail_amp"] * noise.fractal(q * P["detail_freq"] + so, 1.0, 2.0, 4)
        z += P["ridge_amp"] * u * noise.ridged_multi_fractal(q * P["ridge_freq"] + so, 1.0, 2.0, 3, 1.0, 2.0) * 0.5
        return z

    # Rangée 0 = sommets du bord existant ; rangées suivantes = carrés de plus
    # en plus grands, au pas croissant, recousus en "fermeture éclair".
    t0 = [_sq_param(p.x, p.y) for p in p0]
    order = sorted(range(len(p0)), key=lambda i: t0[i])
    p0 = [p0[i] for i in order]
    t0 = [t0[i] for i in order]
    step0 = 8 * H0 / len(p0)

    def zb(t):  # hauteur du bord à la position t (interpolée)
        n = len(t0)
        for i in range(n):
            a, b = t0[i], t0[(i + 1) % n] + (1.0 if i == n - 1 else 0.0)
            tt = t if t >= t0[0] else t + 1.0
            if a <= tt <= b:
                u = (tt - a) / max(1e-9, b - a)
                return p0[i].z + (p0[(i + 1) % n].z - p0[i].z) * u
        return p0[0].z

    mb = MB()
    rows = [(t0, [mb.add_v(p) for p in p0])]
    H, r = H0, 0
    while H < H0 + P["extent"] - 1e-6:
        r += 1
        H = min(H0 + P["extent"], H + step0 + P["spacing_growth"] * (H - H0))
        u = (H - H0) / P["extent"]
        n = max(16, int(round(8 * H / (step0 + P["spacing_growth"] * (H - H0)))))
        w = min(1.0, r / P["blend_rows"])
        w = w * w * (3 - 2 * w)
        ts, ids = [], []
        for k in range(n):
            t = k / n
            x, y = _sq_point(t, H)
            ts.append(t)
            ids.append(mb.add_v((x, y, zb(t) * (1 - w) + field(x, y, u) * w)))
        rows.append((ts, ids))
    for (ta, ia), (tb, ib) in zip(rows, rows[1:]):
        A = list(zip(ta, ia)) + [(ta[0] + 1.0, ia[0])]
        B = list(zip(tb, ib)) + [(tb[0] + 1.0, ib[0])]
        i = j = 0
        while i < len(A) - 1 or j < len(B) - 1:
            if j >= len(B) - 1 or (i < len(A) - 1 and A[i + 1][0] <= B[j + 1][0]):
                mb.add_f_out([A[i][1], A[i + 1][1], B[j][1]], Z)
                i += 1
            else:
                mb.add_f_out([A[i][1], B[j + 1][1], B[j][1]], Z)
                j += 1
    mats = [bpy.data.materials["M_SeabedSand"], bpy.data.materials["M_SeabedRock"]]
    ob = mb.build("SM_SeabedOuter", mats)
    me = ob.data
    me.uv_layers.remove(me.uv_layers[0])
    me.color_attributes.remove(me.color_attributes["Col"])
    for poly in me.polygons:
        poly.material_index = 1 if poly.normal.z < P["rock_slope"] else 0
    save_blend(path)
    export_fbx(ob, os.path.join(ROOT, "Seabed", "SM_SeabedOuter.fbx"))
    report([tank, ob])
    return ob


def build_all():
    write_palette()
    build_fucus()
    build_vesicle()
    build_stones()
    build_fish()
    build_egg()
    build_sand()
    build_seabed_outer()
