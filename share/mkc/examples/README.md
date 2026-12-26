### Examples

* 01-basic
  Simple single .c file.
* 02-no-project
  No project statement in the .mkc file.
* 03-linkflag
  Simple requiring the math library.
* 04-compileflag
  Simple requiring compilation flags.
* 05-multifile
  A project with multiple source files.
* 06-buildfile
  A project where a file must be created based on a dependency.
* 07-object
  An object file is created and then used
* 08-static-library
  A static library is used
* 09-shared-library-origin
  A shared library is used.  RUNPATH is set to ${ORIGIN}/../lib .
* 10-shared-library-abs
  A shared library is used.  RUNPATH is set to the absolute path.
* 11-shared-library-versioned
  A shared library is used.  The library is versioned.
* 12-windows-resources
  Using windows resource files (version, manifest, icon) using the.
  default files.
* 13-windows-resources-sources
  Using windows resource files (version, manifest, icon) with the
  source file and input file specified.
* 14-mixed-languages
  Three different compilers (C, C++, Objective-C).
  Also validates that the checks are assigned to the correct
  compiler specific profile.
