# Dust Circuit 0.15.1 for Windows

Move the mouse up or down in chase or hood view. Click the wheel to recenter the vertical angle. Scrolling changes loot slots. Tab switches views and resets the tilt. Camera tilt is independent of steering and firing.

[Play on this PC](../../release/Dust-Circuit-PC/Windows/DustCircuit.exe) · [Portable ZIP](../../release/Dust-Circuit-PC-0151-Windows.zip)

## Camera checks

The [eight district runs](look.json) sent input through the packaged Unreal game at 1920 × 1080. In each view 180 counts upward changed the pitch by +12.6°. Moving 400 counts down then put the view at −15.4° relative to its starting angle. Larger moves stopped at +30° and −42°. Middle-click restored neutral. Moving the mouse over the district chart left the view unchanged. The tests also switched cameras and checked captured images. The [installed launcher](installed-camera.json) passed a separate Cinder Basin run.

The first release candidate [completed a Solo match](initial-match.json) with both mouse buttons and both wheel directions. An isolated camera run revealed inconsistent tilt from extrapolated mouse movement. The final build counts raw movement once, using the configured sensitivity. All eight districts and the installed launcher were retested after this change. Tests used automated local input.

[Windows package](package.json) · [Development package](development-package.json) · [Source audit](source-audit.json)
