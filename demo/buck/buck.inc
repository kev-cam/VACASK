// Open-loop buck converter: the power stage (stage.inc) with its control
// voltage vc (0..1 V against a 1 V ramp) from a source, which sets the duty
// cycle and whose small-signal excitation drives PAC.
//
// fsw (switching frequency) and vcdc (the control voltage) are control-block
// variables.

include "stage.inc"

// Control voltage with a unit small-signal excitation at harmonic 0 (PAC).
vc (vc 0) v dc=vcdc spur={0} smag=[1]
