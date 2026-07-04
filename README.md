# Building Generator

An Unreal Engine 5.6 plugin for procedurally generating modular buildings along a spline. Draw a footprint, and it stacks floors of tiled wall modules, caps them with roofs, and lets you drive the look from data tables and reusable style templates.

## Features

- **Spline footprint** — draw a building outline in the viewport (the first click sets the height; every later point snaps to it, so the walls stay level on uneven ground).
- **Floors & modules** — each floor tiles wall modules along its own spline. A single shell module resolves its four section meshes (Bottom / Main / Top / Header) from data tables by Role + Section + Thematic.
- **Patterns** — per-floor pattern strings (e.g. `ABBA`); a single letter fills the whole floor; a filler letter stretches to fit; per-segment overrides via the click-a-segment tool.
- **Roofs** — a flat cap on the top floor (matched to the top floor's actual shape), plus **setback roofs**: exact caps computed with a 2D polygon difference (holes preserved) on any floor that a smaller floor above leaves exposed.
- **Corners** — dedicated corner pieces (`ABuilding_Corner` / `BP_Corner`) that bend section meshes around each footprint corner using spline meshes, driven by one corner data table.
- **Materials** — material-instance lookup from a data table by Thematic / Name / Variant.
- **Templates** — save a building's style (Thematic + ground / middle / top patterns) into a `UBuildingTemplate` data asset and apply it to other buildings from the panel.
- **Persistence** — per-floor reshaping and per-segment pattern edits survive a regenerate.

## Structure

- **`BuildingGeneratorRuntime`** — actors and helpers:
  - `ABuildingSpline` (the building), `ABuilding_Floor`, `ABuilding_Module`, `ABuilding_Corner`, `ABuilding_Roof`
  - `UBuildingGeneratorLibrary` — `PlanSegment`, `FindSection`, `FindMaterial`, `GetSectionMeshAtIndex`, …
  - `UBuildingModuleLibrary`, `UBuildingTemplate` (data assets)
- **`BuildingGeneratorEditor`** — the **Building Generator** panel (draw tool, Generate, Save / Apply Template), the spline-draw editor mode, and the segment visualizer.

## Usage

1. Open **Window → Tools → Building Generator**.
2. **Draw Spline** to place a building footprint, then **Generate**.
3. Configure each floor's module library / pattern / theme on the building's `Floors` array.
4. Save a look you like into a **Building Template**, and **Apply Template** to other buildings.

## Requirements

- Unreal Engine 5.6
- Engine plugins (bundled): **ProceduralMeshComponent**, **GeometryProcessing**
