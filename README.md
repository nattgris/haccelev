# Accelev 2 custom firmware

## Structure

The project dir consists of the following subdirectories:

- `src` - The application specific source code and `main.mk` file,
          referenced from `project.mk`. Source code should preferably be as
          platform independent as possible so that hardware specific
          functionality can be stubbed out in a simulation environment.

- `lib` - Any libraries with shared code are linked as submodules into this
          directory and referenced from `project.mk`.

- `tools` - Tools and scripts that are used during the build but are not a
          part of the final application image.

- `esphome` - The ESPHome component and configuration for the gateway
          that connects the charger to Home Assistant, see
          `esphome/README.md`.

- `doc` - Project specific documentation. It could be design
          specifications, source code for manuals and other related
          documents. Documentation shall be in a format that works well
          with version control and the review process.

- `build` - The build dir containing the main Makefile and configuration
            for one particular artifact. If the project produces several
            artifacts, such as for a dual processor system, several
            separate build dirs may be provided. Each can be built
            independently.

The following files in the repo provide important functionality:

- `Makefile` - The top level makefile wraps the different build-dirs'
               targets to implement the standardized targets below and
               provides any custom build functionality for the project as a
               whole.

- `project.mk` - The configuration file for the build system, linking in
                 the makefile fragments for all libraries and modules that
                 use the build system and are used by the project.

- `build/Makefile` - The makefile responsible for building the artifact
                     from this build dir.

- `build/config.mk` - Configuration variables for the particular build
                      configuration in this build dir.

## Building

For normal edit-compile-debug development cycles, a plain `make` (`all`) in
the project root should suffice. To create dfu-files for boot loader use,
the `make release` target can be used. The standardized Make targets are:

- `release` - Builds the final releaseable artifact with an identity
              based on the most recent Git version tag.
- `doc` - Builds publishable documentation from sources in `doc` and/or
          Doxygen API documentation. Target format should be HTML or
          PDF.

Make targets can be prefixed with `docker/` to dispatch the build to a
Docker container to avoid the need to install the correct version of
compilers and other tools on the development machine.

## Releasing

The release procedure consists of first making sure the HEAD is pointing to
the desired release commit, and that it is available in the remote repo
master branch. The worktree should be clean with no unversioned or locally
modified files (check with `git status` and `git clean -ndx` and `git
submodule foreach git clean -ndx`). Any submodules shall all be pointing to
commits that exists in the respective submodule's main branch.

Make an annotated tag with a name based on the desired version, for example
`v1.2.3`. Then, to create a release locally, it should be enough to build
the `release` Make target and archive the artifacts manually. For
repeatability and deterministic builds, the Docker functionality should be
used when building the release, which means to do `make docker/release` in
the project root.
