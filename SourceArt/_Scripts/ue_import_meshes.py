# -*- coding: utf-8 -*-
"""
FIH2 - Import des FBX low poly dans Unreal (Python éditeur), relançable.

Les FBX sont en mètres réels (1 unité Blender = 1 m). Le jeu, lui, est à l'échelle
des anciens placeholders (grain de sable = 1 m, poisson = 2 m...). IMPORT_SCALE
ramène chaque famille à la taille de son placeholder, pour ne toucher à aucun
réglage de gameplay (collisions, EggScale, GrainDiameter, échelles de croissance).

Après l'import : matériaux (instances créées par ue_build_materials.py) et
collisions simples. Lancer ue_build_materials.py AVANT ce script.
"""
import unreal

EAL = unreal.EditorAssetLibrary
SMS = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + "SourceArt/"
MI = "/Game/Material/Instances/"
SHAPE = unreal.ScriptCollisionShapeType

# dossier source, dossier Unreal, échelle d'import, [(mesh, [instances par slot], collision)]
JOBS = [
    # Fucus 0,5 m -> 1 m : taille de l'ancien cube de BP_Kelp (MatureScale = 1).
    ("Fucus", "/Game/Meshs/Entities/Fucus", 2.0, [
        # "STEM_BOX" : boîte autour de la tige seule, lue dans <mesh>.collision.json (voir FUCUS_RACHIS).
        ("SM_Fucus_A", ["MI_Fucus"], "STEM_BOX"),
        ("SM_Fucus_B", ["MI_Fucus"], "STEM_BOX"),
        ("SM_Fucus_C", ["MI_Fucus"], "STEM_BOX"),
        ("SM_Fucus_Young", ["MI_Fucus_Young"], SHAPE.BOX)]),
    # Vésicule 2 cm -> 1 m : taille de l'ancien cube de BP_Food (MatureGrowthScale = 1).
    ("Vesicle", "/Game/Meshs/Entities/Food", 50.0, [
        ("SM_FucusVesicle", ["MI_FucusVesicle"], SHAPE.SPHERE),
        ("SM_FucusVesicle_Pair", ["MI_FucusVesicle"], SHAPE.BOX)]),
    # Sar 0,35 m -> 1 m : longueur de l'ancien SM_Fish_ConvictTang (BP_Fish garde son échelle 2).
    ("Fish", "/Game/Meshs/Entities/Fish", 100.0 / 35.0, [
        ("SM_Fish_DiplodusCervinus", ["MI_Fish_DiplodusCervinus", "MI_Fish_DiplodusCervinus_Fins"], SHAPE.BOX),
        ("SM_Fish_DiplodusCervinus_Fry", ["MI_Fish_DiplodusCervinus_Fry", "MI_Fish_DiplodusCervinus_Fry_Fins"], SHAPE.BOX)]),
    # Coque 2 cm de rayon -> 50 cm : la sphère de base que suppose EcosystemSubsystem (50 x EggScale).
    ("Egg", "/Game/Meshs/Entities/Egg", 25.0, [
        ("SM_FishEgg_Shell", ["MI_FishEgg_Shell"], SHAPE.SPHERE),
        ("SM_FishEgg_Embryo", ["MI_FishEgg_Embryo"], None),
        ("SM_FishEgg_Oil", ["MI_FishEgg_Oil"], None)]),
    # Pierres 0,17-0,57 m -> 0,9-2,9 m (BP_Stone passe à l'échelle 1).
    ("Stones", "/Game/Meshs/Decor/Stones", 5.0, [
        ("SM_Stone_%02d" % i, ["MI_Stone"], SHAPE.NDOP26) for i in range(1, 6)]),
    # Grains ~1,2 cm -> ~1 m : GrainDiameter = 100 cm dans SandSpawner.
    ("Sand", "/Game/Meshs/Decor/Sand", 80.0, [
        ("SM_SandGrain_%02d" % i, ["MI_SandGrain"], SHAPE.SPHERE) for i in range(1, 4)]),
    # Fond : même échelle que SM_SeabedTank, matériaux existants.
    ("Seabed", "/Game/Meshs/Decor", 1.0, [
        ("SM_SeabedOuter", ["/Game/Meshs/Decor/M_SeabedSand", "/Game/Meshs/Decor/M_SeabedRock"], "COMPLEX")]),
]


def fbx_options(scale):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    sm = ui.get_editor_property("static_mesh_import_data")
    sm.set_editor_property("combine_meshes", True)
    sm.set_editor_property("auto_generate_collision", False)
    sm.set_editor_property("generate_lightmap_u_vs", True)
    sm.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    sm.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    sm.set_editor_property("import_uniform_scale", scale)
    return ui


def import_palette():
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", ROOT + "Shared/T_FIH2_Palette.png")
    t.set_editor_property("destination_path", "/Game/Meshs/Shared")
    t.set_editor_property("automated", True)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    tex = unreal.load_asset("/Game/Meshs/Shared/T_FIH2_Palette")
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    EAL.save_loaded_asset(tex)


def import_meshes(only=None):
    tasks = []
    for folder, dest, scale, meshes in JOBS:
        for name, _, _ in meshes:
            if only and name not in only:
                continue
            t = unreal.AssetImportTask()
            t.set_editor_property("filename", ROOT + folder + "/" + name + ".fbx")
            t.set_editor_property("destination_path", dest)
            t.set_editor_property("destination_name", name)
            t.set_editor_property("automated", True)
            t.set_editor_property("replace_existing", True)
            t.set_editor_property("save", False)
            t.set_editor_property("options", fbx_options(scale))
            tasks.append(t)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)


def set_box_from_json(body_setup, path, scale):
    """Remplace la collision simple par UNE boîte (fichier écrit par fih2_meshgen.py, en m, repère du mesh)."""
    import json
    with open(path, encoding="utf-8") as fh:
        d = json.load(fh)
    k = 100.0 * scale                                   # m -> cm, puis échelle d'import de la famille
    b = unreal.KBoxElem()
    b.set_editor_property("center", unreal.Vector(*[c * k for c in d["center"]]))
    for axis, v in zip(("x", "y", "z"), d["size"]):
        b.set_editor_property(axis, v * k)
    ag = body_setup.get_editor_property("agg_geom")
    ag.set_editor_property("box_elems", [b])
    body_setup.set_editor_property("agg_geom", ag)


def setup_meshes(only=None):
    for folder, dest, scale, meshes in JOBS:
        for name, mats, coll in meshes:
            if only and name not in only:
                continue
            sm = unreal.load_asset(dest + "/" + name)
            for i, m in enumerate(mats):
                path = m if m.startswith("/") else MI + m
                mat = unreal.load_asset(path)
                if not mat:
                    raise RuntimeError("matériau manquant : " + path)
                sm.set_material(i, mat)
            SMS.remove_collisions(sm)
            bs = sm.get_editor_property("body_setup")
            if coll == "COMPLEX":
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            elif coll == "STEM_BOX":
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
                set_box_from_json(bs, ROOT + folder + "/" + name + ".collision.json", scale)
            elif coll is not None:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
                SMS.add_simple_collisions(sm, coll)
            EAL.save_loaded_asset(sm)
            b = sm.get_bounds()
            print(name, "x%.3g" % scale, "taille cm", round(2 * b.box_extent.x), round(2 * b.box_extent.y), round(2 * b.box_extent.z))


def run(only=None):
    import_palette()
    import_meshes(only)
    setup_meshes(only)


if __name__ == "__main__":
    run()
