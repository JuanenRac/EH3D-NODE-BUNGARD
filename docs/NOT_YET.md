# EH3D-NODE-BUNGARD: not yet

Good ideas that are not in the current version. Writing them here keeps anybody from implementing them early or twice.

| Idea | Why not yet | Revisit when |
|---|---|---|
| Going back to an older version from the panel | The upload and the change of slot refuse an image that is not newer than the one that runs (`not_newer`); only the bench setting that also lets unsigned images in (off by default) allows it | a bad update shows that another way back is needed |
| The cut of the spindle and the movement by hardware when the stop button is pressed | The firmware reads the button, the brake on wrong tokens, the stop while an image is installed and the wait after a restart are wired (nothing run on a board); the cut that does not depend on the firmware is the second contact of the button on the carrier board, a design on paper | the carrier board is built and the owner decides the wiring |
| The ESP32-P4 board (`p4-eth`) run on a module | The internal Ethernet MAC with the IP101GRI PHY on RMII, the random numbers with no radio, the network with no Wi-Fi and the answers that name the chip are written and the image builds with ESP-IDF, but it was never run and the pin table is not verified (the outputs of the machine stay off until `machine.pinout.enabled` is switched on) | the pin table is checked against the schematic and a module is on the bench |
| The BOOT button as a way to erase the settings on the P4 | The BOOT button of the module is a pin of the Ethernet bus; the pin of the erase button is now a setting of the build (`CONFIG_EH3D_FACTORY_RESET_GPIO`, GPIO 0 on the ESP32-S3 boards, none on the P4) and the owner has not chosen one | the owner picks a free pin for a button of the carrier board and sets it in `sdkconfig.board.p4-eth` (until then an administrator erases the settings from the panel, with the word RESET) |
| The spindle drive on RS-485 confirmed against the manual | The frames of the HY02D223B are written from public descriptions of the drive family | the manual or a drive is on the bench |
| Wi-Fi on the ESP32-P4 | The chip has no radio; it would need a companion chip and its components | a node on the P4 has to be reached without the cable |
| A view of the limit switches | The node sees them only through the lamps of the control unit | the control unit gives them on a line the node can read |
| A second machine on the same node | The node drives one RS-232 line and one spindle | a machine needs it and a board has a second port |
| Encrypted control link | The link is on a trusted network with a token; encryption adds a certificate to look after | the node is reached from outside the workshop |
| Over-the-air update of the panel apart from the firmware | The panel is packed into the image and updated with it | the panel changes more often than the firmware |
