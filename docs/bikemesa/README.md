# BikeMesa course gallery

Each image links to a 1920 × 1080 gameplay capture. The camera, rider and HUD come from the game.

| Course | What to look for |
| --- | --- |
| **1. Red Rock Run**<br>[![Red Rock Run](track01.jpg)](track01.jpg) | Low sunlight across the sandstone shelves and a darker lip under the trail. |
| **2. Powder Line**<br>[![Powder Line](track02.jpg)](track02.jpg) | Blue shadows under the snow cornices and brighter exposed snow. |
| **3. Downtown**<br>[![Downtown](track03.jpg)](track03.jpg) | Tower setbacks, roof lights and varying window proportions above the storefronts. |
| **4. Enchanted Forest**<br>[![Enchanted Forest](track04.jpg)](track04.jpg) | Cool moss in shaded hollows, with morning light through the canopy. |
| **5. Dune Sea**<br>[![Dune Sea](track05.jpg)](track05.jpg) | Longer evening shadows and sand collecting in folds beside the track. |
| **6. Leaf Fall**<br>[![Leaf Fall](track06.jpg)](track06.jpg) | Golden light on the treetops and warm moss on the upper banks. |
| **7. Storm Cliffs**<br>[![Storm Cliffs](track07.jpg)](track07.jpg) | Rain-darkened ledges rising sharply behind the verge. |
| **8. Star Road**<br>[![Star Road](track08.jpg)](track08.jpg) | Faceted violet shelves with cyan light cast by the crystals. |
| **9. Scary Town**<br>[![Scary Town](track09.jpg)](track09.jpg) | Leaning cottages with divided windows, deep eaves and chimneys in the fog. |
| **10. Christmas Town**<br>[![Christmas Town](track10.jpg)](track10.jpg) | Snowdrifts, warm window light and timber details on the cabins. |
| **11. Moon Base**<br>[![Moon Base](track11.jpg)](track11.jpg) | Raised crater rims and dark bowls in the lunar dust. |
| **12. Pier Pressure**<br>[![Pier Pressure](track12.jpg)](track12.jpg) | Low, wind-shaped dunes opening toward the sea. |
| **13. Red Planet**<br>[![Red Planet](track13.jpg)](track13.jpg) | Broken impact rims in rust-colored rock and a low sun. |
| **14. Big Top Tumble**<br>[![Big Top Tumble](track14.jpg)](track14.jpg) | Rolling grass behind the midway and uneven wear along the timber deck. |
| **15. Candy Comet**<br>[![Candy Comet](track15.jpg)](track15.jpg) | Rounded pink drifts with cool shadows above the chocolate banks. |
| **16. Clockwork Toybox**<br>[![Clockwork Toybox](track16.jpg)](track16.jpg) | Painted wooden edges and low green hills behind the toys. |
| **17. Helix Harbor**<br>[![Helix Harbor](track17.jpg)](track17.jpg) | Lower coastal ledges to keep the twisting track visible. |
| **18. Liberty Leap**<br>[![Liberty Leap](track18.jpg)](track18.jpg) | Scattered spectators with varied heights and shirts, and raking light across the stadium. |
| **19. Night Burbs**<br>[![Night Burbs](track19.jpg)](track19.jpg) | Moonlit rooflines at different heights and warm pools beneath streetlights. |

## Rendering

At load time, [ground-light.inc](../../games/bikemesa/ground-light.inc) groups road, cut face and bank vertices by metre of track. Each nearby static mesh contributes a rounded-box signed distance based on its transformed bounds. The nearest surfaces darken the ground. Emissive materials add colored light. The bake keeps the strongest contribution per channel so adjacent parts of a single lamp cannot stack to white.

[relief.inc](../../games/bikemesa/relief.inc) shapes and shades the slopes behind the course. On Moon Base and Red Planet, the signed distance to each crater rim drives its lip and floor. Downtown, Liberty Leap and Night Burbs keep flat foundations for buildings. All courses use vertex colors and conventional meshes on GL and WebGPU. These fields are evaluated during course construction. The physics surface and gameplay random stream remain separate.

## Reproduce the captures

Build the autoplay cart with `scripts/build.sh bikemesa_auto`. With romdev available, run the following from the repository root.

```sh
node games/bikemesa/tools/art-shots.mjs --only survey --out out/gate/play
node games/bikemesa/tools/art-shots.mjs --only survey --gl --wide --frames 690 --out out/gate/wide
```

The survey checks the loaded course number and the renderer's missing shader count. Use `--tracks 3,18,19` to select individual courses.
