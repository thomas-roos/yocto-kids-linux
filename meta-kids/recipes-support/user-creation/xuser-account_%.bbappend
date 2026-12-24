# The kids run games and a web browser as this user. Take it out of "disk" (raw
# access to every disk of the PC) and "shutdown". Specific to this product.
USERADD_PARAM:${PN} = "--create-home --groups video,tty,audio,input --user-group xuser"
