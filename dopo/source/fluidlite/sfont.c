/**
 * @brief A soundfont that does not load (truncated, not a SoundFont) is no
 * soundfont: fluidlite kept the half-made font in the synth's list, over a
 * freed bank, and returned its id as a success, so the first note crashed.
 *
 * @patch deps/fluidlite/src/fluid_synth.c 2532-2532
 */
    if (fluid_sfloader_load(loader, filename) == NULL) {
      loader->data = NULL;
      synth->sfont = fluid_list_remove(synth->sfont, sfont);
      FLUID_FREE(sfont);
      synth->sfont_id--;
      continue;
    }
/* @endpatch */
