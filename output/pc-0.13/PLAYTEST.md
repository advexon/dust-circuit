# Dust Circuit 0.13.0 Windows playtest

## Buggy paint

Factory, Foundry, Breakwater, Alpine and Night Signal are available from the district briefing. Click a paint swatch, press C or use the left face button (X on Xbox). The selection saves to the current Windows player profile. [Compare all five race buggies](liveries/buggy-liveries.jpg)

| Packaged Windows test | Result |
| --- | --- |
| Five Solo starts, Cinder Basin | All five paints appeared on the player's race buggy. All nine bots had the expected materials in every run. Each player buggy drove between 15.8 and 24.8 m and retained its paint through a front-end dent and repair. The next launch restored the last choice. [Solo results and paint checks](liveries/liveries.json) |
| District briefing | Real swatch clicks, keyboard C and Xbox X selected the expected paint. All five static photos differed on the buggy itself. The 1920 × 1080 High preset displayed the selected Night Signal finish on the live turntable. [High-preset menu](high-preview/briefing.png) · [Input and live preview check](high-preview/menu.json) |
| Driving School | The Alpine buggy completed the course, drove 30.7 m, broke two crates, fired both weapon types and returned to the briefing. [School result](practice/check.json) |
| Duos multiplayer, Cinder Basin | Two independent Windows game processes played a complete ten-buggy match over local loopback. Both processes resolved Foundry on the host and Night Signal on the guest. Grit won after 174.3 seconds. [Host standings](network/host.json) · [Guest report](network/guest.json) |

The Shipping and Development packages include all 24 new paint material and texture assets and all five menu portraits. Every file in each ZIP was compared against its extracted Windows folder. [Shipping package](package.json) · [Development package](development-package.json)
