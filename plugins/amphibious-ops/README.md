# Amphibious Operations & Lift System Plugin (`amphibious-ops`)

This native plugin implements real amphibious lift dynamics for Millennium Dawn:
- **Amphibious Lift Model:** Translates `helicopter_operator` hulls and `module_light_flight_deck_*` (ATD/LPD, LPH, LHA/LHD) into real division transport lift capacity.
- **Invasion Cap Enforcement:** Hooks `CCountry::GetNavalInvasionDivisionCap` (`0x101236bc0`) and `COrder::CheckNavalInvasionReady` (`0x100911a90`) to link invasion authorization to naval lift capacity.
- **Task Force Telemetry:** Hooks `CTaskForceViewEntry` stats tooltip (`0x101e15430`) to display Task Force amphibious lift and ship breakdown.
- **Console Command:** `mk_amph` displays national and task force amphibious lift status in the in-game console.
