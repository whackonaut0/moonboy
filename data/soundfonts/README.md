# Soundfonts

The console carries three instruments — Concert Harp, Marimba, Vibraphone — which is what its own
menus need to make their own noises. **Everything a game plays, the game brings.**

`default.mbsf` is what Moonside Editor starts you with and what it puts in the cart when you export: the full
48-instrument VCSL set, 1,108 KB, about 22% of a 5 MB cart. It is a plain file on purpose. Replace
it, or point a project at another one, and your game ships with that instead.

It is generated from `data/soundbank/archive/bank-full-48-instruments.txt`:

```
python3 tools/make_soundbank.py build <a folder with bank.txt and samples/> --blob out.mbsf
```

A smaller game should ship a smaller one. Twelve instruments is nearer 300 KB, and samples recorded
at 16000 Hz instead of 22050 are about 27% smaller again — the output rate is fixed at 22050 and the
mixer resamples, so a sample that does not need the top octave can be stored at half the size.
