require kids-image-dev.bb
require conf/include/ptest-packagelists-kids.inc

SUMMARY = "Kids Linux with the ptests of this layer"
DESCRIPTION = "Runs with tests/ptest.py. Everybody can log in as root."

REQUIRED_DISTRO_FEATURES += "ptest"

IMAGE_INSTALL += "ptest-runner ${@' '.join(p + '-ptest' for p in d.getVar('PTESTS_KIDS').split())}"

# puzzles-sdl has the same programs
KIDS_GAMES:remove = "puzzles"
