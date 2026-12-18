#!/usr/bin/env python3
"""Check PSS + PAC on the buck converter against transient injection.

For each frequency fm = fsw/N this runs:

  * PAC (buck.inc, PSS by shooting, then the conversion-matrix solve),
  * a transient injection: the PSS solution as the initial condition, a
    small sine of frequency fm on the control voltage vc, then the
    Fourier coefficient of out and vc at fm over whole periods of fm after
    the response has settled (fsw/fm is an integer, so the switching
    ripple drops out of the window),
  * the averaged (state-space averaged) model of the same circuit.

The transient injection is the reference: it uses nothing but the
transient analysis.  The averaged model checks the reference below fsw/10.

  check.py [--method td|fd] [--truncharm N] [--reltol R] [--pss-minpts N]
           [--plot FILE.png] [--work DIR]

Exit status 0 when PAC is within --db dB and --deg degrees of the
reference at every frequency, 1 when not, 2 when a run fails or the
reference disagrees with the averaged model.
"""
import argparse, math, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
FSW = 200e3
NS = [2000, 1000, 400, 200, 100, 50, 40, 32, 25, 20, 10, 8, 5, 4, 3]
AMPL = 5e-3      # injected sine on vc (V), against a 1 V ramp
VC = 0.4         # control voltage (duty cycle about 0.41)
SETTLE = 1.5e-3  # the response's own decay is about 0.2 ms

# buck.inc's values, for the averaged model
VIN, VF, RON, RD, RL, ESR, C, L, R = 12, 0.4, 10e-3, 10e-3, 20e-3, 50e-3, 100e-6, 10e-6, 1.0
# Duty cycle of buck.inc's ramp (rise 98%, fall 1%, rest 1%): d = 0.99 vc + 0.01
DDDVC = 0.99


def vacask():
    return os.environ.get('VACASK', 'vacask')


def rawread(path):
    try:
        from vacask.rawfile import rawread as rr
    except ImportError:
        out = subprocess.run([vacask(), '-dp'], capture_output=True, text=True).stdout
        for line in out.splitlines():
            if line.startswith('Python path addition:'):
                sys.path.insert(0, line.split(':', 1)[1].strip())
        from vacask.rawfile import rawread as rr
    return rr(path).get()


def averaged(f, vc=VC):
    """Control-to-output of the averaged CCM buck (switch and diode as
    resistors in their on states, the diode's vf in series)."""
    s = 2j * np.pi * np.asarray(f)
    z = 1 / (1 / R + 1 / (ESR + 1 / (s * C)))
    d = DDDVC * vc + 0.01
    rsw = d * RON + (1 - d) * RD
    return DDDVC * (VIN + VF) * z / (z + s * L + RL + rsw)


RELTOL = 1e-6


def netlist(title, control):
    return f'{title}\n\ninclude "{HERE}/buck.inc"\n\ncontrol\n  var fsw={FSW} vcdc={VC}\n' \
           f'  options reltol={RELTOL}\n{control}endc\n'


def run(d, sim):
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, 'run.sim'), 'w') as f:
        f.write(sim)
    r = subprocess.run([vacask(), '-sp', 'run.sim'], cwd=d, capture_output=True, text=True)
    with open(os.path.join(d, 'run.log'), 'w') as f:
        f.write(r.stdout + r.stderr)
    if r.returncode:
        raise RuntimeError(f'vacask failed in {d}:\n' + (r.stdout + r.stderr)[-600:])


def pac(work, freqs, method, truncharm, minpts):
    d = os.path.join(work, 'pac')
    vals = ', '.join(f'{f!r}' for f in freqs)
    opts = f'  options pss_minpts={minpts}\n' if minpts else ''
    run(d, netlist('Buck PAC', opts +
        f'  analysis pac1 pac method="{method}" tper=1/fsw tstab=2m truncharm={truncharm} maxharm={truncharm} '
        f'outharm=0 values=[{vals}]\n'))
    p = rawread(os.path.join(d, 'pac1.raw'))
    return np.asarray(p['out;0']) / np.asarray(p['vc;0'])


def inject(work, n):
    fm = FSW / n
    tm = 1 / fm
    t0 = math.ceil(SETTLE / tm) * tm
    nwin = max(2, math.ceil(0.5e-3 / tm))
    stop = t0 + nwin * tm
    d = os.path.join(work, f'inject{n}')
    run(d, netlist(f'Buck injection at {fm} Hz',
        '  options rawfile="binary"\n'
        '  analysis pss1 pss tper=1/fsw tstab=2m store="pss" write=0\n'
        f'  alter instance("vc") type="sine" sinedc=vcdc ampl={AMPL} freq={fm}\n'
        f'  analysis tr1 tran step=1n stop={stop} maxstep=1/fsw/200 ic="pss" icmode="uic"\n'))
    p = rawread(os.path.join(d, 'tr1.raw'))
    t = np.asarray(p['time'])
    k = t >= t0 - 1e-15
    tt = t[k]
    e = np.exp(-2j * np.pi * fm * tt)
    phasor = lambda x: np.trapezoid(np.asarray(x)[k] * e, tt)
    return phasor(p['out']) / phasor(p['vc'])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--method', default='td', choices=['td', 'fd'], help='PAC method (default td)')
    ap.add_argument('--truncharm', type=int, default=100, help='fd: harmonics kept (default 100)')
    ap.add_argument('--reltol', type=float, default=1e-6,
                    help='reltol of every run (default 1e-6; the PSS behind PAC and the transient '
                         'reference both need it tight, see README)')
    ap.add_argument('--pss-minpts', type=int, default=0, help='pss_minpts option (0: the default)')
    ap.add_argument('--db', type=float, default=0.2)
    ap.add_argument('--deg', type=float, default=2.0)
    ap.add_argument('--work', default='work')
    ap.add_argument('--plot', help='write a Bode plot of the three to this file')
    ap.add_argument('-j', type=int, default=os.cpu_count())
    a = ap.parse_args()
    global RELTOL
    RELTOL = a.reltol

    freqs = [FSW / n for n in NS]
    with ThreadPoolExecutor(max(1, a.j)) as ex:
        hpac = ex.submit(pac, a.work, freqs, a.method, a.truncharm, a.pss_minpts)
        hinj = list(ex.map(lambda n: inject(a.work, n), NS))
        hpac = hpac.result()
    hinj = np.array(hinj)
    havg = averaged(freqs)

    db = lambda h: 20 * np.log10(np.abs(h))
    deg = lambda h: np.degrees(np.angle(h))
    wrap = lambda x: (x + 180) % 360 - 180
    print(f'method={a.method} reltol={a.reltol}' + (f' truncharm={a.truncharm}' if a.method == 'fd' else '') +
          (f' pss_minpts={a.pss_minpts}' if a.pss_minpts else ''))
    print(f'{"f/Hz":>9}  {"injection":>16}  {"averaged":>16}  {"PAC":>16}  {"PAC-inj":>14}')
    bad_pac = bad_ref = False
    for f, hi, ha, hp in zip(freqs, hinj, havg, hpac):
        ddb, ddeg = db(hp) - db(hi), wrap(deg(hp) - deg(hi))
        mark = ''
        if abs(ddb) > a.db or abs(ddeg) > a.deg:
            bad_pac, mark = True, '  <-'
        if f < FSW / 10 and (abs(db(ha) - db(hi)) > 1.0 or abs(wrap(deg(ha) - deg(hi))) > 5):
            bad_ref, mark = True, mark + '  reference != averaged'
        print(f'{f:9.1f}  {db(hi):7.2f}dB {deg(hi):7.1f}  {db(ha):7.2f}dB {deg(ha):7.1f}  '
              f'{db(hp):7.2f}dB {deg(hp):7.1f}  {ddb:+6.2f}dB {ddeg:+6.1f}{mark}')

    if a.plot:
        import matplotlib
        matplotlib.use('Agg')
        import matplotlib.pyplot as plt
        ff = np.logspace(np.log10(freqs[0]), np.log10(freqs[-1]), 300)
        fig, ax = plt.subplots(2, 1, figsize=(7, 7), sharex=True)
        fig.suptitle(f'Buck control-to-output, PAC method={a.method}' +
                     (f' truncharm={a.truncharm}' if a.method == 'fd' else ''))
        ax[0].semilogx(ff, db(averaged(ff)), 'k--', label='averaged model')
        ax[0].semilogx(freqs, db(hinj), 'o', label='transient injection')
        ax[0].semilogx(freqs, db(hpac), 'x', label='PAC')
        ax[1].semilogx(ff, deg(averaged(ff)), 'k--')
        ax[1].semilogx(freqs, deg(hinj), 'o')
        ax[1].semilogx(freqs, deg(hpac), 'x')
        ax[0].set_ylabel('|vout/vc| [dB]')
        ax[1].set_ylabel('phase [deg]')
        ax[1].set_xlabel('f [Hz]')
        ax[0].legend()
        for x in ax:
            x.grid(True, which='both', alpha=0.3)
        fig.tight_layout()
        fig.savefig(a.plot)

    if bad_ref:
        print('FAIL: the transient reference disagrees with the averaged model')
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
