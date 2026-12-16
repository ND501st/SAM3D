# Pannonia weather field recordings

Each artist marked the linked Freesound recording [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Checked 16 December 2026. These edits use excerpts of Freesound's public high quality MP3 previews. The credits below identify the recordings even though CC0 does not require attribution.

| Game file | Recording and artist | Source interval in seconds | Use |
| --- | --- | --- | --- |
| [`crack.wav`](crack.wav) | [Thunder crack 2, cognito perceptu](https://freesound.org/people/cognito%20perceptu/sounds/347854/) | 1.026–9.626 | Single sharp onset |
| [`snap.wav`](snap.wav) | [Thunder sharp dry crack, cognito perceptu](https://freesound.org/people/cognito%20perceptu/sounds/536900/) | 2.11–10.11 | Dry, broken crack |
| [`peal.wav`](peal.wav) | [Heavy Thunder Strike, BlueDelta](https://freesound.org/people/BlueDelta/sounds/446753/) | 1.16–15.16 | Strong strike and prolonged returns |
| [`roll.wav`](roll.wav) | [Thunder long rumbling, BlueDelta](https://freesound.org/people/BlueDelta/sounds/367702/) | 0–16 | Rolling thunder with little rain |
| [`rumble.wav`](rumble.wav) | [Long Rumbling Thunder, billgrip](https://freesound.org/people/billgrip/sounds/151447/) | 29.86–43.86 | Low, swelling roll with faint rain |
| [`canopy.wav`](canopy.wav) | [Wind through a forest, teadrinker](https://freesound.org/people/teadrinker/sounds/403051/) | 2–22 | 18 second woodland loop |
| [`rain.wav`](rain.wav) | [Rain on grass and leaves, SamsterBirdies](https://freesound.org/people/SamsterBirdies/sounds/584268/) | 29.5–51.5 | 20 second shower loop |

The game positions each mono source independently. The edits fold the preview channels to mono, filter out subsonic noise, roll off highs before resampling and set individual levels. Thunder takes have short onset ramps and faded tails. The loops tame isolated peaks and overlap their ends by two seconds with an equal-power crossfade.

These files ship through Git LFS alongside the weather presets. Keep the standard 44-byte PCM WAV header, 24 kHz sample rate, one channel and 16-bit signed samples. The loader accepts durations from 1 to 24 seconds. No network access, decoder or asset import is required for playback.
