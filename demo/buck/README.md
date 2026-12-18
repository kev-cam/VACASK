# Buck converter: PSS + PAC against transient injection

The small-signal response of a switching power stage (control-to-output,
loop gain, output impedance) has no DC operating point to linearize
around.  SIMPLIS gets it from a periodic operating point and an AC
analysis around it; VACASK's equivalent is `pss` (shooting) followed by
`pac`.  This demo checks VACASK's answer on an open-loop buck converter.

* `buck.inc` -- 12 V in, 200 kHz trailing-edge PWM (1 V ramp), 10 uH with
  20 mOhm, 100 uF with 50 mOhm ESR, 1 Ohm load: about 4.8 V out, duty cycle
  0.41, continuous conduction, LC resonance near 5 kHz.
* `buck.va` -- a switch whose conductance follows its gate, a diode that is
  an on-resistance above `vf` with a smooth knee, and a comparator with a
  `tanh` edge.  Smooth stand-ins for the piecewise-linear elements SIMPLIS
  uses.
* `buck.sim` -- PSS + PAC sweep, 100 Hz to 100 kHz.  Its stores open in
  Surfer (`pac1.svcd`, `pac1.pss.*`).
* `check.py` -- runs PAC at fsw/N for N = 2000 ... 3 (100 Hz ... 66.7 kHz),
  a transient injection at each of those frequencies and the averaged
  model, and compares them.  The transient injection is the reference: the
  PSS solution as the initial condition, a 5 mV sine on `vc`, then the
  Fourier coefficient of `out` and `vc` over whole periods once the
  response has settled.  The averaged model checks the reference.

```
python3 check.py [--truncharm N] [--pss-minpts N] [--plot bode.png] [--work DIR]
```

Exit status 0 when PAC is within 1 dB / 10 degrees of the reference
everywhere, 1 when it is not, 2 when a run fails or the reference disagrees
with the averaged model (0.5 dB / 3 degrees below fsw/10).

## Results (VACASK 7822d46)

The transient reference agrees with the averaged model to within 0.1 dB away
from the resonance (0.5 dB at it), and takes about 10 s for all 15
frequencies.

PAC does not.  With `truncharm=100` it is 10.5 dB high and 180 degrees off
across the whole band (21.54 dB at 100 Hz from the reference, 32.02 dB from
PAC).  More harmonics do not converge to the answer:

| `truncharm` | `pss_minpts` | PAC at 100 Hz | PAC - reference | PAC run time (15 points) |
|---|---|---|---|---|
| 100 | 1000 (default) | 32.02 dB, 180 deg | +10.5 dB, 180 deg | 11 s |
| 200 | 800 | 8.54 dB, 0 deg | -13.0 dB | 61 s |
| 400 | 1600 | 20.44 dB, 0 deg | -1.1 dB | 407 s |

The reference at 100 Hz is 21.54 dB, -0.5 deg.  The error is the same at
every frequency (the shape of the LC filter is right): it is the
modulator's gain, the small-signal effect of the PWM edge moving, that PAC
gets wrong.  Truncated to 100 harmonics, the switch's 1 uS off-state
conductance becomes -8.9 ... +37 S (1.7 S rms over the off interval; 0.4 S
rms at 400 harmonics).

PAC builds the conversion matrix from the Fourier series of the Jacobians
G(t) and C(t) along the periodic orbit, truncated at `truncharm`.  A switch
is a conductance pulse train (100 S on, 1 uS off); its truncated series rings
(Gibbs) with an amplitude of several siemens through the off interval, which
is a different circuit.  The PAC documentation warns about hard switching;
for a power stage no affordable `truncharm` is enough.  What SIMPLIS and
shooting-based PAC elsewhere do instead is solve the linear periodically
time-varying system in the time domain, on the shooting's own time grid
(x(T) = exp(j w T) x(0)), which has no truncation.

## Two more things found here

* The transient residual check fails on node `cx` (C1's ESR node, near
  0 V): the roundoff of C1's charge difference over a small timestep, about
  1e-11 A, exceeds `abstol`, and the residual reference counts C1's net
  current (dq/dt), not the large q/dt terms whose difference it is.  Every
  transient with `maxstep` set stalls at the first switching cycle ("Timestep
  too small"); PSS always sets it.  `buck.sim` and `check.py` turn the
  residual check off (`nr_residualcheck=0`, as SPICE).
* `pac ... writepss=1` writes two periods into `pac1.pss`: the converged
  one, then the period integrated again to record the Jacobians (time goes
  0 ... T twice).
