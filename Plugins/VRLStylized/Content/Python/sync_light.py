"""Copy a selected Directional Light direction into selected VRL instances."""
import unreal as ue


def sync():
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem).get_selected_level_actors()
    lights = [a for a in actors if isinstance(a, ue.DirectionalLight)]
    instances = [a for a in ue.EditorUtilityLibrary.get_selected_assets()
                 if isinstance(a, ue.MaterialInstanceConstant)
                 and "LightWS" in map(str, ue.MaterialEditingLibrary.get_vector_parameter_names(a.get_base_material()))]
    if len(lights) != 1 or not instances:
        raise RuntimeError("Select one Directional Light and at least one VRL material instance.")
    f = lights[0].get_actor_forward_vector()
    with ue.ScopedEditorTransaction("Copy VRL light direction"):
        for mi in instances:
            mi.modify()
            ue.MaterialEditingLibrary.set_material_instance_vector_parameter_value(
                mi, "LightWS", ue.LinearColor(-f.x, -f.y, -f.z, 1))
            ue.MaterialEditingLibrary.update_material_instance(mi)


if __name__ == "__main__":
    sync()
