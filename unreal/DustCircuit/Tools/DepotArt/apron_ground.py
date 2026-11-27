"""Fit stationary loading pavement to the native terrain triangles at edit time."""
import unreal as u


def read_surfaces(actors):
    surfaces = []
    for actor in actors:
        if not actor.actor_has_tag('DistrictGround') or not isinstance(actor, u.StaticMeshActor):
            continue
        mesh = actor.static_mesh_component.static_mesh
        if not mesh:
            continue
        dyn = u.DynamicMesh()
        _, outcome = u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
            mesh, dyn, u.GeometryScriptCopyMeshFromAssetOptions(), u.GeometryScriptMeshReadLOD())
        if outcome == u.GeometryScriptOutcomePins.SUCCESS:
            _, tree = dyn.build_bvh_for_mesh()
            bounds = actor.get_actor_bounds(False)
            surfaces.append((dyn, tree, actor.get_actor_transform(), bounds))
    return surfaces


def surface_z(x, y, surfaces):
    elevations = []
    for dyn, tree, transform, (mid, ext) in surfaces:
        if abs(x - mid.x) > ext.x + 1 or abs(y - mid.y) > ext.y + 1:
            continue
        top = transform.inverse_transform_location(u.Vector(x, y, mid.z + ext.z + 100))
        bottom = transform.inverse_transform_location(u.Vector(x, y, mid.z - ext.z - 100))
        direction = (bottom - top).normal()
        _, hit, _ = dyn.find_nearest_ray_intersection_with_mesh(
            tree, top, direction, u.GeometryScriptSpatialQueryOptions())
        if hit.hit:
            elevations.append(transform.transform_location(hit.hit_position).z)
    return max(elevations) if elevations else None


def place_apron(original, actor_api, surfaces, material, path, tag):
    pos = original.get_actor_location()
    scale = original.get_actor_scale3d()
    forward = original.get_actor_forward_vector()
    right = original.get_actor_right_vector()
    center = pos + forward * (-1530 * scale.x) + right * (1090 * scale.y)
    count = 19
    vertices, indices, uvs, heights = [], [], [], []
    for row in range(count):
        for col in range(count):
            u0, v0 = col / (count - 1), row / (count - 1)
            pt = center + forward * ((u0 * 2 - 1) * 1530 * scale.x) + right * ((v0 * 2 - 1) * 1220 * scale.y)
            z = surface_z(pt.x, pt.y, surfaces)
            heights.append(z)
            vertices.append((pt.x - center.x, pt.y - center.y, (z if z is not None else center.z) + 2.5 - center.z))
            uvs.append((v0, u0))
            if row and col:
                i = len(vertices) - 1
                for face in [(i-count-1, i-1, i), (i-count-1, i, i-count)]:
                    zs = [heights[j] for j in face]
                    if None not in zs and max(zs) - min(zs) < 120:
                        indices.append(face)
    assert indices, (path, center)
    buf = u.GeometryScriptSimpleMeshBuffers()
    buf.vertices, buf.triangles, buf.uv0 = vertices, indices, uvs
    dyn = u.DynamicMesh()
    dyn.append_buffers_to_mesh(buf)
    library = u.EditorAssetLibrary
    if library.does_asset_exist(path):
        mesh = library.load_asset(path)
        _, status = u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn, mesh, u.GeometryScriptCopyMeshToAssetOptions(), u.GeometryScriptMeshWriteLOD())
    else:
        options = u.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.enable_recompute_tangents = True
        options.enable_recompute_normals = True
        options.enable_collision = False
        mesh, status = u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn, path, options)
    assert status == u.GeometryScriptOutcomePins.SUCCESS, path
    mesh.set_material(0, material)
    assert library.save_loaded_asset(mesh, False)
    apron = actor_api.spawn_actor_from_class(u.StaticMeshActor, center, u.Rotator())
    apron.set_actor_label('Ground-fitted loading apron | ' + original.get_actor_label())
    apron.tags = [tag, 'DepotApron']
    component = apron.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_collision_profile_name('NoCollision')
    component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    component.set_cast_shadow(False)
    component.set_editor_property('min_draw_distance', 0)
    component.set_editor_property('ld_max_draw_distance', 25000)
    return apron
