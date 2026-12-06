# Resources

- `presets/` — factory presets (JSON), embedded into the binary via `juce_add_binary_data`.
- `wavetables/` — factory wavetables are generated procedurally at runtime (see `src/dsp/WavetableFactory.cpp`); this folder is for optional user/example `.wav` tables.
