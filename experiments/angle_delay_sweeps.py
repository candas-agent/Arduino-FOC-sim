#!/usr/bin/env python3
"""More runs of sketches/angle_delay (see angle_delay.py): observer, delay and bandwidth sweeps, errors of the motor
values and of the halls, slow MCU, hoverboard wheel, shock and hall wire cut at speed.
python3 experiments/angle_delay_sweeps.py <Arduino-FOC> <Arduino-FOC-drivers> <output folder>
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import angle_delay as A  # noqa: E402

OUT = os.path.abspath(sys.argv[3])
os.makedirs(OUT, exist_ok=True)
exe = A.build_all(os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), OUT)

# observer, delay, bandwidth
J={}
isr=dict(A.LOOPS['isr']); lp=dict(A.LOOPS['loop']); D=73e-6
for sh in (0,25e-6,50e-6,75e-6):
    J['obs cur isr shift%d'%(sh*1e6)]={**isr,'mode':2,'kind':3,'observer_shift':sh,'delay':D}
J['obs cur isr shift50 noadv']={**isr,'mode':2,'kind':3,'observer_shift':50e-6}
J['obs est isr shift50 adv']={**isr,'mode':1,'kind':3,'observer_shift':50e-6,'delay':D}
for sh in (0,47e-6): J['obs cur loop shift%d'%(sh*1e6)]={**lp,'mode':2,'kind':3,'observer_shift':sh,'delay':86e-6}
for sh in (0,50e-6): J['both cur isr shift%d'%(sh*1e6)]={**isr,'mode':2,'kind':4,'observer_shift':sh,'delay':D}
for d in (40,60,73,90,110): J['delay est isr %d'%d]={**isr,'mode':1,'kind':0,'delay':d*1e-6}
for d in (60,86,100,120): J['delay est loop %d'%d]={**lp,'mode':1,'kind':0,'delay':d*1e-6}
for bw in (2000,3000,4000):
  for k in (0,2):
    for d in (0,D): J['bw%d kind%d isr %s'%(bw,k,'adv' if d else 'raw')]={**isr,'mode':2,'kind':k,'bw':bw,'delay':d}
    for d in (0,86e-6): J['bw%d kind%d loop %s'%(bw,k,'adv' if d else 'raw')]={**lp,'mode':2,'kind':k,'bw':bw,'delay':d}
f103={'loop_us':505,'calc_us':400,'loop_jit':.1,'pwm':20000}; fi={'isr_div':8,'calc_us':355,'pwm':20000}
for n,c,d in (('f103 loop',f103,700e-6),('f103 isr400us',fi,598e-6)):
  for m in (1,2):
    for a in (0,d): J['%s %s %s'%(n,'est' if m==1 else 'cur','adv' if a else 'raw')]={**c,'mode':m,'kind':2,'delay':a,'bw':150 if m==2 else 1000}
r=A.run_many(exe,OUT + '/s',J); A.table(r)

# errors, slow MCU
J={}
isr=dict(A.LOOPS['isr']); lp=dict(A.LOOPS['loop']); D=73e-6; O=50e-6
b=lambda **k:{**isr,'mode':2,'kind':4,'observer_shift':O,'t_up':2,'tsim':2.1,**k}
J['both cur']=b(); J['both est adv']=b(mode=1,delay=D); J['smooth cur']=b(kind=2); J['smooth est adv']=b(kind=2,mode=1,delay=D)
err=dict(hea=5,heb=-5,hda=4,hjit=1)
J['hall errors: smooth cur']=b(kind=2,**err); J['hall errors: smooth est adv']=b(kind=2,mode=1,delay=D,**err)
J['hall errors: both cur']=b(**err); J['hall errors: both est adv']=b(mode=1,delay=D,**err)
for n,k,m in (('smooth',2,2),('smooth',2,1),('both',4,2)): J['hall late (defer): %s %s'%(n,'cur' if m==2 else 'est')]=b(kind=k,mode=m,delay=D if m==1 else 0,hall_defer=1)
for n,x in (('deadtime .4us',dict(tsw=.4e-6)),('kv+5',dict(known_kv=1.05)),('kv-5',dict(known_kv=.95)),('L+30',dict(known_l=1.3)),('L-30',dict(known_l=.7)),('R+50',dict(known_r=1.5)),('noise .5A',dict(cs_noise=.5))):
    J[n+': smooth est adv']=b(kind=2,mode=1,delay=D,**x); J[n+': both cur']=b(**x)
f=dict(isr_div=8,calc_us=355,kind=2)
for m in (1,2):
  for a in (0,598e-6): J['f103 isr400 %d %s'%(m,'adv' if a else 'raw')]=b(**{**f,'mode':m,'delay':a,'bw':150 if m==2 else 1000})
g=dict(isr_div=2,calc_us=47,kind=2)
for m in (1,2):
  for a in (0,98e-6): J['isr every 2 periods %d %s'%(m,'adv' if a else 'raw')]=b(**{**g,'mode':m,'delay':a})
J['isr 25kHz est adv']=b(kind=2,mode=1,pwm=25000,delay=58e-6)
A.table(A.run_many(exe,OUT + '/s2',J))

# hoverboard wheel, events
J={}
isr=dict(A.LOOPS['isr']); lp=dict(A.LOOPS['loop']); D=73e-6; O=50e-6; R=A.RPM
b=lambda **k:{**isr,'mode':2,'kind':4,'observer_shift':O,'t_up':2,'tsim':2.1,**k}
J['isr/2 est adv98']=b(isr_div=2,calc_us=47,kind=2,mode=1,delay=98e-6)
A.table(A.run_many(exe,OUT + '/s3',J))
W=dict(pp=15,R=.155,L=.39e-3,kv=17.17,J=.0058,tc=.186,vbus=36,w_top=600*R,i_target=10,pwm=16000,kind=2)
J={}
for n,c,d in (('loop 505',dict(loop_us=505,calc_us=355,loop_jit=.1),700e-6),('isr 375',dict(isr_div=6,calc_us=355),560e-6)):
  for m,mn in ((0,'volt'),(1,'est'),(2,'cur')):
    for a in (0,d): J['wheel F103 %s %s %s'%(n,mn,'adv' if a else 'raw')]={**W,**c,'mode':m,'delay':a,'bw':100,'t_up':3,'tsim':3.1}
A.table(A.run_many(exe,OUT + '/s4',J),(50,100,200,300,400,500,550,590))
# events
def ev(name,rows,t0,t1):
    r=[x for x in rows if t0<=x['t']<=t1]
    print('%-34s min tpa %4.0f%%  peak %4.0f A  max err %4.0f  hall_bad %d  end: rpm %5.0f iq %5.1f tpa %4.0f%%'%(name,100*min(x['tpa'] for x in r),max(x['ipk'] for x in r),max(x['err_max'] for x in r),r[-1]['hall_bad'],r[-1]['rpm'],r[-1]['iq'],100*r[-1]['tpa']))
J={}
K={'smooth':2,'both':4,'observer':3}
for n,k in K.items():
  for m in (1,2):
    q=dict(kind=k,mode=m,delay=D if m==1 else 0,t_up=1)
    J['shock %s %d'%(n,m)]=(b(**q,t_shock=1.05,w_shock=1000*R,a_shock=3e5,w_after=6500*R,tsim=2.2),())
    J['shock mild %s %d'%(n,m)]=(b(**q,t_shock=1.05,w_shock=1000*R,a_shock=3e4,w_after=6500*R,tsim=2.2),())
    J['stop %s %d'%(n,m)]=(b(**q,t_shock=1.05,w_shock=0,a_shock=3e5,w_after=6500*R,tsim=2.2),())
    c=dict(w_top=5000*R,t_shock=1.4,a_shock=700,shock_len=9,tsim=2.4)
    J['cut %s %d'%(n,m)]=(b(**q,**c,w_shock=300*R),((1.1,'hall_open=a'),))
    if k==4: J['cut nodetect %s %d'%(n,m)]=(b(**q,**c,w_shock=300*R,detect=0),((1.1,'hall_open=a'),))
r=A.run_many(exe,OUT + '/ev',J)
for n,x in r.items():
    if n.startswith('cut'):
        ev(n+' at speed',x,1.09,1.39)
        for s in (4000,3000,2000,1500,1000,800,500):
            z=[y for y in x if y['t']>1.4 and abs(y['rpm']-s)<60]
            print('    %d: tpa %.0f iq %.1f ipk %.0f'%(s,100*z[0]['tpa'],z[0]['iq'],z[0]['ipk']),end='')
        print()
    else: ev(n,x,1.04,1.24); ev('   after',x,1.3,2.15)
