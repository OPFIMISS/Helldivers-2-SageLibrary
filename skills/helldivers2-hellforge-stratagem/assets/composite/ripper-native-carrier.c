/* Original integration excerpt, HellForge 0.4 / SDK16 / build 25480438.
 * Requires the surrounding Field-Support declarations. Not a standalone mod.
 * User confirmed sniper recovery on 2026-12-06; the later ammo-12 change is
 * offline-checked. Run before the native trigger chooses its pellet loop. */
static void ripper_select_native_carrier(CompositeWeapon* w)
{
    w->mode=native_mode_read(w->entity,w->mode);
    HfProjectileWeapon* weapon=hf_record(tech_mod,composite_weapons[COMPOSITE_RIPPER-1],HfProjectileWeapon);
    if (weapon) {
        const uint32_t round=composite_rounds[w->mode?6:5];
        HF_API(tech_mod)->write((uintptr_t)&weapon->projectile,&round,4);
        HF_API(tech_mod)->write((uintptr_t)&weapon->weapon_function_projectile_type,&round,4);
    }
    const float spread=w->mode?0.0f:400.0f;
    HfWeaponData* data=hf_record(tech_mod,composite_weapons[COMPOSITE_RIPPER-1],HfWeaponData);
    if (data) {
        HF_API(tech_mod)->write((uintptr_t)&data->horizontal_spread,&spread,4);
        HF_API(tech_mod)->write((uintptr_t)&data->vertical_spread,&spread,4);
    }
    composite_ripper_begin(w);
}
