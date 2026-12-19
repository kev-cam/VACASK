// Closed-loop buck converter: the power stage (stage.inc) regulated to
// 4.8 V by a type-III compensator around an ideal error amplifier, with a
// Middlebrook injection source in the loop for its loop gain.
//
//   out --vinj-- x --R1--+-- n --+--R2--C1--+-- vc (PWM comparator)
//                 \--R3--C3--/   |          |
//                                +----C2----+
//                         n --Rb-- 0,  e1: vc = A (vref - V(n))
//
// vinj (x out) is in series with the loop: V(x) - V(out) is its value, 0
// for the operating point and the PAC excitation for the small signal.
// The loop is driven from x and returns at out, so the loop gain is
// T = -V(out)/V(x) (PAC: -out;0 / x;0).  The compensator, with an ideal
// amplifier, is Zf/Zin: zeros at 1/(2 pi R2 C1) and 1/(2 pi (R1+R3) C3),
// about 2.5 kHz each (the LC resonance is 5 kHz), poles at 1/(2 pi R3 C3)
// = 33 kHz (the capacitor's ESR zero) and 1/(2 pi R2 C1 C2/(C1+C2)) =
// 99 kHz (fsw/2), and an integrator.  check_loop.py holds these values.

include "stage.inc"

model vcvs vcvs

vref (vref 0) v dc=1
vinj (x out) v dc=0 spur={0} smag=[1]
// (the compensator's parts are cr1 ... for the R1 ... of the drawing)
cr1 (x n) r r=10k
cr3 (x n3) r r=850
cc3 (n3 n) c c=5.6n
crb (n 0) r r=2.6316k
cr2 (n n2) r r=1.65k
cc1 (n2 vc) c c=39n
cc2 (n vc) c c=1n
e1 (vc 0 vref n) vcvs gain=1e5
