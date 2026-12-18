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
* `buck.sim` -- PSS + time-domain PAC (`method="td"`), 100 Hz to 100 kHz,
  about 2 s.  Its stores open in Surfer (`pac1.svcd`, `pac1.pss.*`).
* `check.py` -- runs PAC at fsw/N for N = 2000 ... 3 (100 Hz ... 66.7 kHz),
  a transient injection at each of those frequencies and the averaged
  model, and compares them.  The transient injection is the reference: the
  PSS solution as the initial condition, a 5 mV sine on `vc`, then the
  Fourier coefficient of `out` and `vc` over whole periods once the
  response has settled.  The averaged model checks the reference.

```
python3 check.py [--method td|fd] [--truncharm N] [--reltol R] [--pss-minpts N]
                 [--plot bode.png] [--work DIR]
```

`VACASK` in the environment names the simulator (default: `vacask` on the
PATH).  Exit status 0 when PAC is within 0.2 dB / 2 degrees of the
reference everywhere, 1 when it is not, 2 when a run fails or the
reference disagrees with the averaged model (1 dB / 5 degrees below
fsw/10; the averaged model leaves out some losses and is 0.5 dB off at the
resonance).  About 55 s on 20 cores, most of it the transient injections.

## Results

With `reltol=1e-6` the time-domain PAC agrees with the transient reference
to 0.00 dB and 0.0 degrees from 100 Hz to 50 kHz, and to 0.06 dB / 0.2
degrees at 66.7 kHz (fsw/3): 21.43 dB at 100 Hz, the resonance peak 26.22 dB
at 5 kHz, -13.06 dB at 50 kHz.

The conversion-matrix PAC (`method="fd"`, the default) does not, and does
not converge as `truncharm` grows (reltol 1e-3, VACASK 7822d46):

| `truncharm` | `pss_minpts` | PAC at 100 Hz | PAC - reference | PAC run time (15 points) |
|---|---|---|---|---|
| 100 | 1000 (default) | 32.02 dB, 180 deg | +10.5 dB, 180 deg | 11 s |
| 200 | 800 | 8.54 dB, 0 deg | -13.0 dB | 61 s |
| 400 | 1600 | 20.44 dB, 0 deg | -1.1 dB | 407 s |

(At reltol 1e-6, `truncharm=100`: +9.0 dB, 180 deg.)  The error is the same
at every frequency: it is the modulator's gain, the small-signal effect of
the PWM edge moving, that the conversion matrix gets wrong.  It is built
from the Fourier series of the Jacobians along the periodic orbit,
truncated at `truncharm`; truncated to 100 harmonics, the switch's 1 uS
off-state conductance becomes -8.9 ... +37 S (1.7 S rms over the off
interval; 0.4 S rms at 400 harmonics).  The time-domain method solves the
linear periodically time-varying system on the shoot's own timepoints
instead, and truncates nothing (docs/cmd-analysis-pac.md).

The tolerance matters for both the PSS behind PAC and the transient
reference: at the default `reltol=1e-3` the time-domain PAC's gain moves
by up to 0.3 dB with the timestep (`pss_minpts` 1000, 4000, 16000: 21.25,
21.52, 21.42 dB at 100 Hz), and so does a finite difference of two PSS
solutions; at `reltol=1e-6` both give 21.43 dB at every timestep.

## Found and fixed on the way

* The transient residual check stalled this circuit at node `cx` (C1's ESR
  node, near 0 V) whenever `maxstep` was set, which PSS always does: the
  roundoff of C1's charge difference over a small timestep (about
  1e-11 A) exceeded `abstol`, and the reference counted C1's net current,
  not the charges whose difference it is.  The residual tolerance now has a
  floor of 16 eps alpha |q| (docs/cmd-options-nr.md).
* `pac ... writepss=1` wrote two periods into `pac1.pss`: the converged
  one, then the period integrated again to record the Jacobians.
* A refactorization reuses an earlier timepoint's pivot order; where a
  capacitance or conductance passes through zero (test_pac2.sim: C = 0 at
  T/4) that gave garbage in the shoot's monodromy and the time-domain PAC.
  Both now factor again with pivoting when KLU's pivot ratio drops below
  1e-10.
* With `tran_method="am"` and `tran_maxord` 3 or 4 the shoot's monodromy
  (and the PNOISE adjoint) carried the Adams-Moulton G history on rows with
  no charge, where it is zero but for roundoff, and AM3/AM4 amplify that
  roundoff without bound (about 1e198 per 1000 steps).  The term is now
  restricted to reactive rows (test_pac3.sim).
