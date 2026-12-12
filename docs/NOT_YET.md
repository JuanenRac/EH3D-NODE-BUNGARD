# EH3D-NODE-BUNGARD: not yet

Good ideas that are not in the current version. Writing them here keeps anybody from implementing them early or twice.

| Idea | Why not yet | Revisit when |
|---|---|---|
| Refusing an older uploaded version | A signed `.bin` uploaded in the panel may be an older release on purpose: it is the way back after a bad update | an older signed image turns out to be a risk, or the owner wants a confirmation for going back |
| The emergency-stop input on a pin, the brake on wrong tokens, the stop while an image is installed and the wait after a restart in the firmware | The rules are written and tested on a computer; the firmware does not call them yet, and the carrier board is a design on paper | the carrier board is built and the owner decides the wiring |
| A view of the limit switches | The node sees them only through the lamps of the control unit | the control unit gives them on a line the node can read |
| A second machine on the same node | The node drives one RS-232 line and one spindle | a machine needs it and a board has a second port |
| Encrypted control link | The link is on a trusted network with a token; encryption adds a certificate to look after | the node is reached from outside the workshop |
| Over-the-air update of the panel apart from the firmware | The panel is packed into the image and updated with it | the panel changes more often than the firmware |
