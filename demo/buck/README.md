# Buck converter: PSS + PAC against transient injection, open and closed loop

The small-signal response of a switching power stage (control-to-output,
loop gain, output impedance) has no DC operating point to linearize
around.  SIMPLIS gets it from a periodic operating point and an AC
analysis around it; VACASK's equivalent is `pss` (shooting) followed by
`pac`.  This demo checks VACASK's answer on a buck converter: its
control-to-output response open loop, and its loop gain closed loop (see
"Closed loop" below).

* `stage.inc` -- the power stage: 12 V in, 200 kHz trailing-edge PWM (1 V
  ramp), 10 uH with 20 mOhm, 100 uF with 50 mOhm ESR, 1 Ohm load: about
  4.8 V out, duty cycle 0.41, continuous conduction, LC resonance near
  5 kHz.
* `buck.inc` -- open loop: the stage with its control voltage `vc` from a
  source, which carries the PAC excitation.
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

## Closed loop: the loop gain

* `stage.inc` -- the power stage, shared: `buck.inc` drives its control
  voltage from a source (open loop), `loop.inc` from a type-III
  compensator around an error amplifier (gain 1e5, 1 V reference), which
  regulates the output to 4.8 V.  The compensator's zeros are at 2.5 kHz
  (below the LC resonance), its poles at 33 kHz (the ESR zero) and 99 kHz
  (fsw/2).
* `vinj`, a voltage source in series with the loop between `out` and the
  compensator's input `x`, is Middlebrook's injection: 0 V for the
  operating point, the PAC excitation for the small signal.  The loop is
  driven from `x` and returns at `out`, so the loop gain is
  T = -V(out)/V(x) = -`out;0`/`x;0`.
* `loop.sim` -- PSS + time-domain PAC of the loop gain, 100 Hz to 100 kHz,
  about 3 s.  In Surfer's spectrum pane: `spectrum_table_add pac1.raw`,
  `spectrum_ratio_add pac1.raw -out[0] x[0]`, `spectrum_margins on` (the
  Bode plot with the phase margin at the 0 dB crossing and the gain margin
  at -180 deg).
* `check_loop.py` -- PAC against a transient injection (a 5 mV sine on
  `vinj`, T = -V(out)/V(x) from the Fourier coefficients), and against
  Gvc H: the open-loop control-to-output (buck.inc's PAC at the loop's
  control voltage) times the compensator's transfer function.  Then the
  margins from PAC on a sweep of 10 points a decade, and from the averaged
  model.  About 50 s.

The PSS does not start from an operating point: at t=0 the ramp is at 0 V,
the switch must be partly on, deep in the comparator's tanh behind the
1e5 amplifier, and Newton does not find that (a nodeset does not help).
`icmode="uic"` with the capacitors' voltages at regulation does, and the
stabilisation transient settles the rest.

Results (reltol 1e-6): the time-domain PAC agrees with the transient
injection to 0.00 dB / 0.0 deg from 100 Hz to 50 kHz and to 0.08 dB /
0.4 deg at 66.7 kHz (fsw/3).  The loop crosses 0 dB at 18.4 kHz with
74.0 deg of phase margin, and its phase does not reach -180 deg below
fsw/2 (-141 deg at 100 kHz).  The averaged model times the compensator
puts the crossover at 19.5 kHz (73.8 deg).

Gvc H is 0.57 dB above the measured loop gain at every frequency below
the resonance.  In the closed loop the control voltage carries the
compensator's share of the output ripple (53 mV peak to peak, falling at
the PWM edge at about a fifth of the ramp's slope), and that changes the
modulator's gain; the open-loop Gvc, driven from a clean source, has no
such ripple.  Neither has the averaged model: it is the kind of effect
that needs the switching waveforms, which PSS + PAC has and SIMPLIS has.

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
