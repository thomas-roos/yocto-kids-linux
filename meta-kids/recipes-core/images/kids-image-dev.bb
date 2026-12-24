require kids-image.bb

SUMMARY = "Kids Linux for tests: root can log in without a password"
DESCRIPTION = "Never give this image away: everybody can log in as root."

IMAGE_FEATURES += "allow-empty-password allow-root-login empty-root-password"
