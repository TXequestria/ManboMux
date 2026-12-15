# Optional SDCC-MDF components

The [project](../sdcc-project.json) registers this directory with SDCC-MDF. ManboMux has no separate components. Its firmware sources are in `src/`, `hal/` and `init/`. Keep host tests outside component directories to avoid compiling them into the target image.

See the [SDCC-MDF extension](https://marketplace.visualstudio.com/items?itemName=Dzantemir.sdcc-mdf) for the component manifest format.
