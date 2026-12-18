// Open-loop buck converter: 12 V in, 200 kHz trailing-edge PWM, about 4.8 V
// out into 1 Ohm.  The control voltage vc (0..1 V against a 1 V ramp) sets
// the duty cycle; its small-signal source drives PAC.  check.py holds the
// same values for its averaged model: change both together.
//
// fsw (switching frequency) and vcdc (the control voltage) are control-block
// variables.

load "resistor.osdi"
load "capacitor.osdi"
load "inductor.osdi"
load "buck.va"

model r resistor
model c capacitor
model l inductor
model v vsource
model sw gsw
model d pwldio
model cmp pwmcmp

parameters tsw=1/fsw vinv=12 cw=0.01

vin (vin 0) v dc=vinv
// Ramp: rises 0 -> 1 V over 98% of the period, falls in 1%, rests 1%.
vramp (ramp 0) v type="pulse" val0=0 val1=1 delay=0 rise=0.98*tsw fall=0.01*tsw width=0 period=tsw
// Control voltage with a unit small-signal excitation at harmonic 0 (PAC).
vc (vc 0) v dc=vcdc spur={0} smag=[1]
xcmp (g vc ramp) cmp w=cw
s1 (vin sw g) sw ron=10m roff=1M
d1 (0 sw) d ron=10m vf=0.4
l1 (sw lx) l l=10u
rl (lx out) r r=20m
c1 (out cx) c c=100u
resr (cx 0) r r=50m
rload (out 0) r r=1
