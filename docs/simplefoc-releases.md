# When SimpleFOC publishes a release

The tests follow the `dev` branch of SimpleFOC, so most of the work is done before its release. From version 1.0 of this simulator on, each release of Arduino-FOC
or of Arduino-FOC-drivers is followed by these checks, and by a minor version of the simulator (1.1, 1.2...).

1. **What changed, and is it played?** This lists the files that changed, by entry of [coverage.md](coverage.md):

   ```
   python3 suite/coverage.py --since v2.4.0 --drivers-since v1.0.9     # from the last releases to what the tests use
   ```

   It says whether the file is played, not whether each new function has a test: read the changes of the played files too.
2. **New or changed behaviour**: a test for each new function; a test whose expected result changed on purpose is adapted, with the reason.
   What is left out is written in `docs/coverage.yaml`.
3. **Around the library**: the versions of the Arduino cores the release supports, compared with those the simulated boards use ([frameworks.md](frameworks.md)).
4. **The release itself**: the three suites with `--lib` and the tag of the release, compared with the previous one. A test that passed on the previous release and fails
   on the new one is a regression.
5. **The references** are made again if the release differs from the `dev` they were made on, and the [list of bugs](known-bugs.yaml) says which ones the release fixes.
6. **The minor version**: its notes name the release of SimpleFOC it was checked with.

The same command can be run at any time on `dev`, to adapt the tests without waiting for the release.
