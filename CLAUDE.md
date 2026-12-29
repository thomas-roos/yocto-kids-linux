# Rules for this project

- **Never check a written USB stick automatically.** `scripts/write-usb.sh` only writes. Reading
  the stick back (`--check`) is only for when the user asks for it: do not add it to a command
  for the user, and do not make it the default again.
