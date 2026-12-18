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
