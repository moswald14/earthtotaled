"""Original PS2-proportioned props, wildlife and mono one-shots for the Infested World."""
import math
import random
import struct
import wave
from meshkit import Mesh, OUT

def bicycle():
    m=Mesh()
    for x in (-55,55):
        # Meshkit torus uses x, y or z as the axle.
        m.paint('DarkMetal').torus((x,0,34),31,3,'y',24,6)
        for i in range(8):
            a=i*math.pi/8
            m.paint('Steel').beam((x-30*math.cos(a),0,34-30*math.sin(a)),(x+30*math.cos(a),0,34+30*math.sin(a)),.8,4)
    for a,b in [((-55,0,34),(-17,0,79)),((-17,0,79),(0,0,30)),((0,0,30),(-55,0,34)),((0,0,30),(35,0,82)),((35,0,82),(-17,0,79)),((35,0,82),(55,0,34)),((35,0,82),(32,0,98))]:
        m.paint('Greenline').beam(a,b,2.6,7)
    m.paint('DarkMetal').ellipsoid((-18,0,84),(13,7,4),12,6)
    m.paint('Steel').beam((32,-23,98),(32,23,98),2,8)
    m.paint('Rust').beam((0,-13,30),(0,13,30),2.2,6)
    m.save('SM_FieldBicycle')

def wildlife():
    m=Mesh()
    for pos,size in [((0,0,21),(27,13,16)),((19,0,34),(13,10,11)),((-22,0,25),(7,7,7))]:
        m.paint('Hide').ellipsoid(pos,size,12,8)
    for side in (-1,1):
        m.paint('Hide').beam((17,side*5,38),(11,side*9,60),4.2,7,.5)
        m.paint('DarkMetal').ellipsoid((26,side*7.6,37),(2,1.6,2),8,5)
        m.paint('Hide').ellipsoid((-12,side*9,8),(15,5,6),10,5)
        m.paint('Hide').ellipsoid((18,side*8,6),(9,3,3.7),10,5)
    m.save('SM_InfestedRabbit')
    m=Mesh()
    for y in (-58,58):m.paint('Bark').box((0,y,97),(20,19,194))
    m.paint('Bark').box((0,0,195),(25,146,17))
    m.paint('Rust').ellipsoid((0,0,137),(35,35,46),16,7)
    m.paint('Copper').torus((0,0,113),35,5,'z',20,6)
    m.paint('Steel').beam((0,0,104),(0,0,80),4,7)
    m.paint('Cloth').beam((0,0,84),(0,18,42),2,6)
    m.save('SM_ReclamationBell')

def sound(name,duration,signal):
    hz=24000
    with wave.open(str(OUT/('S_'+name+'.wav')),'wb') as f:
        f.setparams((1,2,hz,0,'NONE','not compressed'))
        data=bytearray()
        for i in range(int(hz*duration)):
            t=i/hz
            env=min(1,t/.012,(duration-t)/.04)
            data.extend(struct.pack('<h',int(max(-1,min(1,signal(t)*env))*24500)))
        f.writeframes(data)

if __name__=='__main__':
    OUT.mkdir(parents=True,exist_ok=True)
    wildlife();bicycle();tau=2*math.pi;rng=random.Random(1270)
    sound('RailHorn',1.85,lambda t:(1-math.exp(-6*t))*min(1,(1.85-t)/.4)*sum(math.sin(tau*f*t+.045*math.sin(8*t))+.22*math.sin(tau*f*3*t) for f in (147,184,220))*.21)
    sound('CrossingBell',.80,lambda t:sum(math.sin(tau*f*t)*math.exp(-t*d)*w for f,d,w in [(730,6,.5),(1323,8,.25),(2971,15,.15)]))
    sound('ShieldPing',.34,lambda t:math.exp(-10*t)*(.57*math.sin(tau*(1350*t-1150*t*t))+.17*math.sin(tau*1960*t)))
    sound('SuitImpact',.27,lambda t:math.exp(-17*t)*(.65*math.sin(tau*(160*t-215*t*t))+.28*rng.uniform(-1,1)))
    # Three shell taps, a rough two-part stag cough and a pitched hare warning.
    def taps(t, times, decay):
        return sum(math.exp(-decay*(t-start)) for start in times if t>=start)
    sound('AlertWorker',.72,lambda t:taps(t,(0,.13,.32),16)*(.42*math.sin(tau*240*t)+.18*math.sin(tau*803*t)+.12*rng.uniform(-1,1)))
    sound('AlertStag',.91,lambda t:taps(t,(.03,.38),6.8)*(.38*math.sin(tau*(115*t-21*t*t)+.8*math.sin(tau*30*t))+.24*rng.uniform(-1,1)))
    sound('AlertHare',.63,lambda t:taps(t,(.025,.25),10)*(.38*math.sin(tau*(1370*t-840*t*t)+.55*math.sin(tau*51*t))+.13*math.sin(tau*2050*t)))
