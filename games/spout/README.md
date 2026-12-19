# Spout

The spider and downpipe use the same pressed paper stock. The pipe’s blue
wash contains short pigment streaks along its length. A little light in
the coral marking keeps the spider readable in shadow. The rain and snow
use a stable particle index for each streak’s size and speed, so the
shower keeps moving while the player holds still.

## Review the climb

From the repository root, build with `scripts/build.sh spout spout_auto`.
Run `node tests/gate.mjs spout-climb spout-wash spout-sun --hosts native,romdev --gpu both`
to compare sunny play, the wash and the return of the sun across renderers.

For a motion check, run the `spout_auto` cart in Romdev at 1920×1080.
Watch the sunlit paper around frame 500 and the storm around frames
810–900. Look for the coral marking in the pipe’s shadow, repeated seams
on the paper and streaks that fall in lockstep.

## Launcher frames

Use a fresh Romdev load at 1920×1080 for each shot. The title comes from
`spout.wasc` after 220 frames. Load `spout_auto.wasc` with the first command
`env SPOUT_START_LEVEL=N` and step the frame count below. The second shot
continues into the tower after the cottage run.

| Shot | Starting level N | Frames | Scene |
|---|---:|---:|---|
| 1 | 1 | 875 | Cottage Downpipe in the rain |
| 2 | 1 | 1900 | Tower Drainpipe under the moon |
| 3 | 4 | 825 | Icicle Spout in the snow |
| 4 | 3 | 1200 | Barn Gutter as the bird approaches |
