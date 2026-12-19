#!/usr/bin/env python3
"""Check the closed-loop buck's loop gain (loop.inc) against transient injection.

The loop is broken for the small signal by vinj, a voltage source in
series with it between out and the compensator's input x (Middlebrook's
injection): driven from x, returning at out, so the loop gain is
T = -V(out)/V(x) at the injected frequency.  For each fm = fsw/N this runs:

  * PAC (PSS by shooting from the regulated state, time-domain PAC):
    T = -out;0 / x;0,
  * a transient injection: the PSS solution as the initial condition, a
    small sine of frequency fm on vinj, then T = -V(out)/V(x) from the
    Fourier coefficients at fm over whole periods of fm once the response
    has settled (the reference: nothing but the transient analysis),
  * T = Gvc(f) H(f): the open-loop control-to-output (buck.inc's PAC, at
    the closed loop's control voltage) times the compensator's transfer
    function (the circuit's values, an amplifier of gain 1e5), and the
    same with the averaged model's Gvc.  The ripple of the closed loop's
    control voltage is not in Gvc; below fsw/10 the first checks the
    reference.

Then the margins from PAC on a finer sweep: where |T| crosses 0 dB (the
phase margin there) and where the phase crosses -180 deg (the gain margin),
linear in log f between points, as Surfer's spectrum pane finds them.

  check_loop.py [--reltol R] [--plot FILE.png] [--work DIR] [-j N]

Exit status 0 when PAC is within --db dB and --deg degrees of the
reference at every frequency, 1 when not, 2 when a run fails or the
reference disagrees with Gvc H below fsw/10 (1 dB / 5 deg).
"""
import argparse, math, os, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

import check
from check import FSW, NS, SETTLE, HERE, averaged, rawread, run

AMPL = 5e-3  # injected sine on vinj (V)

# loop.inc's compensator
R1, R3, C3, RB, R2, C1, C2, A = 10e3, 850, 5.6e-9, 2.6316e3, 1.65e3, 39e-9, 1e-9, 1e5

# The regulated state the PSS starts from (loop.sim's, see there)
IC = '{"out", 4.8, "cx", 4.8, "x", 4.8, "n3", 4.8, "n", 1, "n2", 1, "vc", 0.41}'

RELTOL = 1e-6


def compensator(f):
    """V(vc)/V(x) of the type-III network around the amplifier
    vc = A (vref - V(n)); about -Zf/Zin."""
    s = 2j * np.pi * np.asarray(f)
    yin = 1 / R1 + 1 / (R3 + 1 / (s * C3))
    yf = 1 / (R2 + 1 / (s * C1)) + s * C2
    y = yin + yf + 1 / RB
    return -yin / (yf + y / A)


def netlist(title, control, inc='loop.inc', var=''):
    return f'{title}\n\ninclude "{HERE}/{inc}"\n\ncontrol\n  var fsw={FSW}{var}\n' \
           f'  options reltol={RELTOL}\n{control}endc\n'


PSS = f'tper=1/fsw tstab=2m icmode="uic" ic={IC}'


def pac_loop(work, freqs, name='pac'):
    d = os.path.join(work, name)
    vals = ', '.join(f'{f!r}' for f in freqs)
    run(d, netlist('Buck loop gain PAC',
        f'  analysis pac1 pac method="td" {PSS} outharm=0 values=[{vals}] writepss=1\n'))
    p = rawread(os.path.join(d, 'pac1.raw'))
    s = rawread(os.path.join(d, 'pac1.pss.raw'))
    # the control voltage's mean over the period (time-weighted)
    t, vc = np.asarray(s['time']), np.asarray(s['vc'])
    return -np.asarray(p['out;0']) / np.asarray(p['x;0']), np.trapezoid(vc, t) / (t[-1] - t[0])


def gvc(work, freqs, vc):
    d = os.path.join(work, 'gvc')
    vals = ', '.join(f'{f!r}' for f in freqs)
    run(d, netlist('Buck open-loop PAC at the loop\'s control voltage',
        f'  analysis pac1 pac method="td" tper=1/fsw tstab=2m outharm=0 values=[{vals}]\n',
        inc='buck.inc', var=f' vcdc={float(vc)!r}'))
    p = rawread(os.path.join(d, 'pac1.raw'))
    return np.asarray(p['out;0']) / np.asarray(p['vc;0'])


def inject(work, n):
    fm = FSW / n
    tm = 1 / fm
    t0 = math.ceil(SETTLE / tm) * tm
    nwin = max(2, math.ceil(0.5e-3 / tm))
    stop = t0 + nwin * tm
    d = os.path.join(work, f'inject{n}')
    run(d, netlist(f'Buck loop injection at {fm} Hz',
        '  options rawfile="binary"\n'
        f'  analysis pss1 pss {PSS} store="pss" write=0\n'
        f'  alter instance("vinj") type="sine" sinedc=0 ampl={AMPL} freq={fm}\n'
        f'  analysis tr1 tran step=1n stop={stop} maxstep=1/fsw/200 ic="pss" icmode="uic"\n'))
    p = rawread(os.path.join(d, 'tr1.raw'))
    t = np.asarray(p['time'])
    k = t >= t0 - 1e-15
    tt = t[k]
    e = np.exp(-2j * np.pi * fm * tt)
    phasor = lambda x: np.trapezoid(np.asarray(x)[k] * e, tt)
    return -phasor(p['out']) / phasor(p['x'])


def margins(f, t):
    """[(Hz, phase margin)], [(Hz, gain margin)] of a loop gain t sampled
    at the ascending frequencies f"""
    db = 20 * np.log10(np.abs(t))
    deg = np.degrees(np.unwrap(np.angle(t)))
    lf = np.log10(f)
    pm, gm = [], []
    for i in range(len(f) - 1):
        a, b = db[i], db[i + 1]
        if (a > 0 >= b) or (a < 0 <= b):
            x = a / (a - b)
            pm.append((10 ** (lf[i] + x * (lf[i + 1] - lf[i])),
                       (deg[i] + x * (deg[i + 1] - deg[i]) + 360) % 360 - 180))
        u, v = deg[i] + 180, deg[i + 1] + 180
        for k in range(math.ceil(min(u, v) / 360), math.floor(max(u, v) / 360) + 1):
            lv = 360 * k
            if (u < lv <= v) or (u > lv >= v):
                x = (lv - u) / (v - u)
                gm.append((10 ** (lf[i] + x * (lf[i + 1] - lf[i])), -(a + x * (b - a))))
    return pm, gm


def describe(pm, gm):
    s = (f'0 dB at {pm[0][0] / 1e3:.2f} kHz, phase margin {pm[0][1]:.1f} deg' if pm
         else 'no 0 dB crossing')
    s += ('; -180 deg at {:.2f} kHz, gain margin {:.1f} dB'.format(gm[0][0] / 1e3, gm[0][1]) if gm
          else '; the phase does not reach -180 deg')
    return s


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--reltol', type=float, default=1e-6,
                    help='reltol of every run (default 1e-6, see README)')
    ap.add_argument('--db', type=float, default=0.2)
    ap.add_argument('--deg', type=float, default=2.0)
    ap.add_argument('--work', default='work-loop')
    ap.add_argument('--plot', help='write a Bode plot of the loop gain to this file')
    ap.add_argument('-j', type=int, default=os.cpu_count())
    a = ap.parse_args()
    global RELTOL
    RELTOL = check.RELTOL = a.reltol

    freqs = [FSW / n for n in NS]
    # 10 points a decade, 100 Hz to fsw/2, for the margins
    sweep = [float(f) for f in np.logspace(2, math.log10(FSW / 2), 31)]
    with ThreadPoolExecutor(max(1, a.j)) as ex:
        jpac = ex.submit(pac_loop, a.work, freqs)
        jsweep = ex.submit(pac_loop, a.work, sweep, 'sweep')
        hinj = np.array(list(ex.map(lambda n: inject(a.work, n), NS)))
        hpac, vc = jpac.result()
        tsweep, _ = jsweep.result()
    hgvc = gvc(a.work, freqs, vc)
    hcomp = compensator(freqs)
    hpred = -hgvc * hcomp
    havg = -averaged(freqs, vc) * hcomp

    db = lambda h: 20 * np.log10(np.abs(h))
    deg = lambda h: np.degrees(np.angle(h))
    wrap = lambda x: (x + 180) % 360 - 180
    print(f'loop gain T = -V(out)/V(x), reltol={a.reltol}, control voltage {vc:.4f} V')
    print(f'{"f/Hz":>9}  {"injection":>16}  {"Gvc H":>16}  {"averaged H":>16}  {"PAC":>16}  {"PAC-inj":>14}')
    bad_pac = bad_ref = False
    for f, hi, hg, ha, hp in zip(freqs, hinj, hpred, havg, hpac):
        ddb, ddeg = db(hp) - db(hi), wrap(deg(hp) - deg(hi))
        mark = ''
        if abs(ddb) > a.db or abs(ddeg) > a.deg:
            bad_pac, mark = True, '  <-'
        if f < FSW / 10 and (abs(db(hg) - db(hi)) > 1.0 or abs(wrap(deg(hg) - deg(hi))) > 5):
            bad_ref, mark = True, mark + '  reference != Gvc H'
        print(f'{f:9.1f}  {db(hi):7.2f}dB {deg(hi):7.1f}  {db(hg):7.2f}dB {deg(hg):7.1f}  '
              f'{db(ha):7.2f}dB {deg(ha):7.1f}  {db(hp):7.2f}dB {deg(hp):7.1f}  {ddb:+6.2f}dB {ddeg:+6.1f}{mark}')

    ff = np.array(sweep)
    pm, gm = margins(ff, tsweep)
    print('PAC:            ' + describe(pm, gm))
    fa = np.logspace(2, math.log10(FSW / 2), 3000)
    print('averaged model: ' + describe(*margins(fa, -averaged(fa, vc) * compensator(fa))))

    if a.plot:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
        fig, ax = plt.subplots(2, 1, figsize=(7, 7), sharex=True)
        fig.suptitle('Buck loop gain T = -V(out)/V(x)')
        tavg = -averaged(fa, vc) * compensator(fa)
        ax[0].semilogx(fa, db(tavg), 'k--', label='averaged model x H')
        ax[0].semilogx(ff, db(tsweep), '-', label='PAC (time-domain)')
        ax[0].semilogx(freqs, db(hinj), 'o', label='transient injection')
        ax[1].semilogx(fa, np.degrees(np.unwrap(np.angle(tavg))), 'k--')
        ax[1].semilogx(ff, np.degrees(np.unwrap(np.angle(tsweep))), '-')
        ax[1].semilogx(freqs, deg(hinj), 'o')
        ax[0].axhline(0, color='grey', lw=0.8)
        ax[1].axhline(-180, color='grey', lw=0.8)
        for f, p in pm[:1]:
            ax[1].annotate(f'PM {p:.1f} deg', (f, p - 180), textcoords='offset points', xytext=(6, -12))
            ax[1].vlines(f, -180, p - 180, lw=2)
        ax[0].set_ylabel('|T| [dB]')
        ax[1].set_ylabel('phase [deg]')
        ax[1].set_xlabel('f [Hz]')
        ax[1].set_xlim(fa[0], fa[-1])
        ax[0].legend()
        for x in ax:
            x.grid(True, which='both', alpha=0.3)
        fig.tight_layout()
        fig.savefig(a.plot)

    if bad_ref:
        print('FAIL: the transient reference disagrees with Gvc H')
        return 2
    print('PAC agrees with the transient reference' if not bad_pac else
          f'PAC differs from the transient reference by more than {a.db} dB / {a.deg} deg')
    return 1 if bad_pac else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except RuntimeError as e:
        print(e)
        sys.exit(2)
