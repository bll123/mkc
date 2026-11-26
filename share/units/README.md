
### Units

These are brief descriptions of the units.  The full description and
usage should go into the wiki.

##### commonpaths

Some systems have common paths where software is installed. e.g.
MacPorts on MacOS is in /opt/local.  This modules checks for the
common paths and sets the compiler and link flags to include these
paths.

##### fortify_flags

Sets the compiler and link flags to fortify the code against buffer
overflows.

##### libintl

Checks for the 'libintl' library and determines the correct compiler
flags to link in 'libintl'

##### sanitize_flags

Sets up the compiler and link flags for using address sanitization.
