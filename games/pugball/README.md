# Pugball

The stadium lighting comes from the moods in `tools/make-stadiums.mjs`.
Run `node games/pugball/tools/make-stadiums.mjs` from the repository root
after editing those settings. The generator writes the five stadium scenes
and the title, including the bowl’s reverb, shadow cascades and Neon Kennel
Bowl’s clustered lighting and fog.

## Review the pitch

Build with `scripts/build.sh pugball pugball_auto`. Run
`node tests/gate.mjs pugball-kickoff pugball-split4 --hosts native,romdev --gpu both`
to compare a single camera and four simultaneous views.

For a close view of the surface, run the `pugball_auto` cart at 1920×1080
in Romdev with `PUG_ART_AIPLAY=1`. Switch stadiums with `PUG_STADIUM`.

- At Barkley Park (1), watch frames 350–410. The cut height, spread and
  heading vary across the grass. Check the centre circle and its shadow
  as the camera pulls back.
- At Sunset Sands (3), watch frames 780–820. Look across the curved banks
  and under the players for repeating ripples. The sand uses grain and
  compacted patches so the floor stays legible under the stands.

## Refresh the launcher

The title, cover, icon and backdrop share the parade lighting in
`assets/scenes/title.cwscene`. Adjust the title mood in the generator
to move the roof shadow without changing the five match scenes.

After building both carts, capture the parade and four matches through
Romdev. Review each frame against the labels in `art/art.json` before
running the second command to replace the art.

```sh
node games/pugball/tools/art-shots.mjs --only title,cover,icon,shots --out out/pugball-gallery
node games/pugball/tools/art-shots.mjs --post --art --out out/pugball-gallery
```
