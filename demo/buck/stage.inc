// The buck converter's power stage: 12 V in, 200 kHz trailing-edge PWM
// (the comparator turns the switch on while the control voltage vc is above
// the 1 V ramp), about 4.8 V out into 1 Ohm.  buck.inc drives vc from a
// source (open loop), loop.inc from an error amplifier (closed loop).
// check.py holds the same values for its averaged model: change both
// together.
//
// fsw (switching frequency) is a control-block variable.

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
xcmp (g vc ramp) cmp w=cw
s1 (vin sw g) sw ron=10m roff=1M
d1 (0 sw) d ron=10m vf=0.4
l1 (sw lx) l l=10u
rl (lx out) r r=20m
c1 (out cx) c c=100u
resr (cx 0) r r=50m
rload (out 0) r r=1
