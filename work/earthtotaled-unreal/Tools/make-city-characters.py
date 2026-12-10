"""Sculpt Shelter 09's field crews and campaign companions in world centimetres."""
from math import cos, sin, tau
from pathlib import Path
import json
import runpy
from meshkit import Mesh, OUT, STATS, unit, cross, sub

reclamation = runpy.run_path(str(Path(__file__).with_name('make-reclamation.py')))


def cloth(m, material, sections, folds=.035, count=32):
    """Sewn elliptical sections, with shared radial normals and continuous fabric grain."""
    rings = []
    for row, (x, y, z, rx, ry) in enumerate(sections):
        ring = []
        for j in range(count):
            a = tau*j/count
            ripple = 1 + folds*(sin(7*a+.36*row)+.5*cos(11*a-.28*row))
            ring.append((x+rx*cos(a)*ripple,y+ry*sin(a)*ripple,z+folds*15*sin(3*a+.47*row)))
        rings.append(ring)
    m.paint(material)
    def normal(row, j):
        ring = rings[row]
        return unit(cross(sub(ring[(j+1)%count],ring[(j-1)%count]),
                          sub(rings[min(row+1,len(rings)-1)][j],rings[max(row-1,0)][j])))
    for row in range(len(rings)-1):
        for j in range(count):
            k=(j+1)%count
            indices=[(row,j),(row,k),(row+1,k),(row+1,j)]
            m.face([rings[i][n] for i,n in indices],
                   [(u/count,sections[i][2]/70) for (i,_),u in zip(indices,(j,j+1,j+1,j))],
                   [normal(i,n) for i,n in indices])
    m.face(list(reversed(rings[0])));m.face(rings[-1])


def cord(m, mat, points, radius):
    for a,b in zip(points,points[1:]):
        m.paint(mat).beam(a,b,radius,12,1)


def strap(m, material, points, width):
    for a,b in zip(points,points[1:]):
        dy,dz=b[1]-a[1],b[2]-a[2]
        length=max(.01,(dy*dy+dz*dz)**.5)
        v=(0,-dz/length*width/2,dy/length*width/2)
        pts=[tuple(p[i]+side*v[i] for i in range(3)) for p,side in ((a,1),(a,-1),(b,-1),(b,1))]
        m.paint(material).face(pts);m.face(pts[::-1])


def head(m, style):
    skin='FieldSkin'
    jaw={'helmet':8.3,'patrol':6.7,'yard':7.4,'hood':6.1}[style]
    cloth(m,skin,[(2.4,0,147.4,5.1,jaw*.66),(3.5,0,150,7.3,jaw),(2,0,154,9,jaw+.85),
                  (1,0,160,10,9.3),(0,0,166,10.2,9.7),(0,0,170,9.6,9),
                  (-.4,0,174,7.7,7.7),(-1,0,176,3.6,4.1)],.004,40)
    m.paint(skin).ellipsoid((11.6,0,157),(2.6,1.85,2.05),18,10)
    cord(m,skin,[(10.1,0,163.5),(11.8,0,159),(12.4,0,157.4)],1.28)
    for side in (-1,1):
        m.paint(skin).ellipsoid((.7,side*9.1,159),(2.2,1.45,3.6),18,9)
        m.paint('Hide').ellipsoid((1.,side*10.3,159),(1.15,.45,1.95),14,7)
        m.paint('Hide').ellipsoid((9.35,side*4.3,161.8),(.62,2.25,1.08),18,9)
        m.paint('Plaster').ellipsoid((9.82,side*4.3,161.85),(.43,1.65,.63),16,8)
        m.paint('DarkMetal').ellipsoid((10.23,side*4.1,161.88),(.29,.64,.65),12,7)
        cord(m,'Hide',[(9.5,side*2,164),(9,side*4.6,164.8),(8.2,side*6.8,164.3)],.64)
        cord(m,skin,[(9.8,side*2.4,160.7),(9.4,side*5,160.2),(8.3,side*6.6,160.7)],.46)
        if style=='yard':
            cord(m,'BootLeather',[(9.4,side*5.8,158),(10.15,side*6.1,155),(10,side*4.9,153)],.30)
        if style=='patrol':
            cord(m,'Hide',[(11.3,side*.3,155),(11.15,side*1.9,154.8),(10.5,side*3.2,154.3),(9.9,side*4,153.6)],.65)
            cord(m,'Hide',[(0,side*9.8,165),(1.5,side*9.6,161),(1.4,side*9,157.7)],.88)
    cord(m,'Hide',[(9.65,-3,152.8),(10.65,-.8,152.5),(10.65,1.2,152.6),(9.6,3,152.9)],.42)
    if style!='hood':
        m.paint('BootLeather').ellipsoid((-3.5,0,167),(8.6,9.45,8.7),24,12)


def cap(m, style):
    if style=='helmet':
        cloth(m,'WatchTwill',[(-1,0,166,11.3,10.5),(-1.6,0,167.5,13,12),(-2,0,171,12.1,11.4),
                               (-2,0,176,10.2,9.7),(-3,0,179,6.2,5.7),(-3,0,180,1.4,1.7)],.009)
        cloth(m,'BootLeather',[(-1.6,0,166.7,13.2,12.3),(-1.6,0,168.2,13.2,12.3)],.003)
        for s in (-1,1):
            cord(m,'BootLeather',[(-2,s*10.3,167),(3,s*9.7,157),(5,s*6.2,150.2),(6,s*2.2,149.2)],.65)
        m.paint('YardDuck').box((.9,-11.45,171.4),(5,.7,3.1),bevel=.4)
    elif style=='hood':
        cloth(m,'YardDuck',[(-7,0,142,8,11),(-7,0,151,8,11),(-6.5,0,163,8.3,11.1),(-4,0,170,9.7,10.3),
                            (-2,0,174,10,10),(-2,0,176.8,7.6,7.8),(-2,0,178,2.4,2.8)],.027)
        for s in (-1,1):
            cord(m,'BootLeather',[(8,s*5.7,172.8),(6,s*9.2,168),(3,s*10,157),(0,s*9.7,149)],.8)
    else:
        mat='IndigoWool' if style=='patrol' else 'YardDuck'
        cloth(m,mat,[(0,0,166.3,12.5,11.4),(-.2,0,169.4,12.8,11.6),(-.9,0,173.5,12.1,11.1),
                     (-1.9,0,177.2,9.1,8.6),(-3,0,179,3.6,4)],.012)
        cloth(m,mat,[(-.15,0,165.9,12.7,11.6),(-.15,0,168.4,12.8,11.7)],.004)
        m.paint('BootLeather').ellipsoid((10.2,0,166.35),(8.2,10.1,.86),32,9)
        cord(m,mat,[(6.7,-8.1,174.4),(7.5,-4.5,176.1),(7.3,0,176.8),(7.5,4.5,176.1),(6.7,8.1,174.4)],.29)


def human(name, style):
    watch=style in ('helmet','patrol')
    coat={'helmet':'WatchTwill','patrol':'IndigoWool','hood':'YardDuck','yard':'IndigoWool'}[style]
    trouser='IndigoWool' if style in ('helmet','hood') else 'WatchTwill'
    m=Mesh()
    for s in (-1,1):
        y=s*10.2
        cloth(m,trouser,[(-2,y+s*2,13,5.7,5.8),(-2.2,y+s*2,23,6.1,6.1),(-3.1,y+s,37,6.8,7.1),
                         (1.5,y+s*.8,46,7.9,7.3),(3.6,y,51,8.3,7.9),(.4,y,60,8.7,8.2),(-1,y,78,10.4,9.7),(-1,y,91,11,10)],.053)
        m.paint('BootLeather').ellipsoid((3.3,y+s*2,8.5),(12.8,6.9,6.3),24,10)
        m.paint('Rubber').box((3.4,y+s*2,3),(25.4,13.5,4),bevel=1.6)
        cloth(m,'BootLeather',[(-2,y+s*2,7,7.5,6.6),(-2.4,y+s*2,16,6.9,6.4),(-2,y+s*2,21.5,6.9,6.2)],.024)
        for z in (12,15.3,18.4):cord(m,'Canvas',[(4.5,y+s*2-2.7,z),(5.25,y+s*2+.4,z+1.15),(4.5,y+s*2+3,z)],.42)
        m.paint(trouser).box((0,y+s*8,65),(12,3.2,12),bevel=1.4)
    cloth(m,coat,[(-2,0,78,14.7,20.4),(-2,0,81,15.4,20.8),(-1,0,94,13.8,18),(-.5,0,106,13.6,19),
                  (0,0,120,15,22),(1,0,132,14.7,23.6),(0,0,140,11.4,21.8),(0,0,145,8,10.1)],.038)
    cloth(m,'BootLeather',[(-1,0,92.8,14.8,18.9),(-1,0,96.4,14.5,18.6)],.013)
    cloth(m,'IndigoWool' if coat!='IndigoWool' else 'WatchTwill',[(0,0,140,10.4,12),(1,0,144.4,10.1,11.1),(1,0,148.7,7.7,8.9)],.025)
    m.paint('FieldSkin').beam((0,0,144),(2.4,0,153),5.6,22,1)
    for s in (-1,1):
        elbow=(1 if watch else -1,s*26.3,113.4)
        hand=(19,20,107) if watch and s==1 else (33,8.5,112) if watch else (7,s*25.7,91)
        cloth(m,coat,[(elbow[0],s*26.3,109.4,5.5,4.9),(.2,s*26.1,114.9,6.8,5.7),
                      (-.2,s*25.2,121,7.2,5.8),(.7,s*23.3,130,8.1,6.6),
                      (.8,s*21,136.2,8.4,7),(.1,s*18.6,139.6,6.9,6.1),(-.3,s*16.8,141.2,4,4)],.039,28)
        m.paint(coat).beam(elbow,hand,6.35,22,.69)
        wrist=tuple(.18*elbow[i]+.82*hand[i] for i in range(3))
        m.paint('BootLeather').beam(wrist,hand,4.9,18,.94)
        m.paint('BootLeather' if watch else 'FieldSkin').ellipsoid(hand,(5.6,3.7,4.6),20,10)
        for finger in range(4):
            x,y,z=hand
            m.ellipsoid((x+2.4,y-2.25+finger*1.55,z-2.7),(2.2,.95,2.6-finger*.22),10,7)
        m.paint(coat).box((14.3,s*9,124),(3.2,10.4,9),bevel=1.1)
        m.paint('BootLeather').box((15.8,s*9,128),(1.5,10.9,1.6),bevel=.4)
        m.paint('Steel').ellipsoid((16.65,s*9,127.7),(.36,.68,.6),12,7)
        if watch:
            m.paint('YardDuck').ellipsoid((1,s*28.1,132),(4.5,1.2,3.5),16,8)
            m.paint('Canvas').box((1,s*29.3,132),(3.8,.45,.8),bevel=.2)
    strap(m,'BootLeather',[(6.8,-16.5,140.4),(15.6,-11.5,133),(17.6,-3,122),(15.9,7,109),(10.5,15,97)],4.4)
    m.paint('Steel').box((16.9,6.5,110.3),(1.45,5.3,3.1),yaw=7,bevel=.5)
    cord(m,'Canvas',[(14.6,.2,130),(15.2,.3,118),(14.2,.5,108),(13.1,.4,98)],.5)
    for z in (100,108,117,133):m.paint('BootLeather').ellipsoid((14.1,1.7,z),(1.1,.8,.8),12,6)
    # The back is often the first read when following the watch. Give the two volunteers different equipment.
    if style=='helmet':
        cloth(m,'YardDuck',[(-14,0,95,4,12),(-16,0,100,7,15),(-16,0,115,8,15),(-15,0,129,7.8,14),(-14,0,134,4,12)],.05)
        m.paint('WatchTwill').beam((-19,-18,130),(-19,18,130),6.5,26,.97)
        for s in (-1,1):
            cord(m,'BootLeather',[(-20,s*10,97),(-23.7,s*10,109),(-24,s*10,123),(-24.8,s*10,130),(-22,s*10,135)],1.4)
            m.paint('Steel').box((-25,s*10,116),(1.3,4.8,3.6),bevel=.4)
    else:
        strap(m,'BootLeather',[(-6,-19,139),(-13,-12,133),(-16,-2,121),(-15,10,109),(-9,17,99)],4.6)
        m.paint('YardDuck' if style!='hood' else 'IndigoWool').ellipsoid((-9,17,99),(9.8,6.4,10.8),28,14)
        m.paint('BootLeather').box((-16,18,102),(3.1,11.5,8.2),bevel=1.4)
        if style=='patrol':
            cord(m,'DarkMetal',[(-6,-16,115),(-8,-18,143),(-12,-22,164)],.70)
            m.paint('BootLeather').box((-8,-17,114),(7.2,5.5,12),bevel=1.0)
    head(m,style);cap(m,style)
    m.save('SM_'+name)


def friends():
    m=Mesh()
    for s in (-1,1):
        leg=[(0,s*15,102),(-10,s*17,60),(2,s*17,17)]
        cord(m,'Steel',leg,4.2)
        m.paint('AlloyHull').beam(leg[0],leg[1],8,22,.65)
        m.paint('BootLeather').ellipsoid((6,s*17,9),(15,7.8,7.9),22,12)
        m.paint('Gold').ellipsoid(leg[1],(7.3,7.5,7),18,9)
        arm=[(0,s*25,139),(-2,s*34,113),(11+(s>0)*7,s*30,98+(s>0)*8)]
        cord(m,'AlloyHull',arm,4.8)
        m.paint('Gold').ellipsoid(arm[0],(9,9.4,9.2),24,12)
        m.paint('Steel').torus(arm[1],5.4,1.9,'y',24,8)
        x,y,z=arm[-1]
        for j in (-1,0,1):
            cord(m,'Steel',[(x,y+j*2.4,z),(x+4,y+j*2.8,z-4),(x+6,y+j*2.7,z-6.8)],1.1)
    cloth(m,'AlloyHull',[(0,0,94,12,15),(-1,0,107,13,17),(1,0,126,17,23),(0,0,139,14,23),(0,0,145,8,10)],.005)
    for z in (107,112,117):m.paint('Rubber').torus((1,0,z),14,.85,'z',28,8)
    strap(m,'YardDuck',[(10,-16,140),(17,-10,131),(18,-2,124),(16,7,113),(13,14,101)],7.2)
    cord(m,'Rubber',[(-8,-18,135),(-14,-24,122),(-12,-24,105),(-7,-18,100)],1.75)
    m.paint('Steel').beam((0,0,143),(3,0,156),5.3,24,.86)
    m.paint('AlloyHull').ellipsoid((3,0,163),(13.8,15.7,11.3),32,16)
    for s,r in [(-1,6),(1,3.7)]:
        pos=(15.6,s*6,163.7)
        m.paint('BootLeather').torus(pos,r,1.45,'x',28,8)
        m.paint('CircuitLight').ellipsoid(pos,(1.5,r-1,r-1),22,12)
    m.paint('Gold').torus((-1,14,163),5,1.4,'y',22,8)
    cord(m,'Steel',[(-4,-12,168),(-8,-15,179),(-12,-16,182)],.95)
    m.save('SM_SaltMechanic')
    # Reuse the same jointed spitter body at every meeting; a field sling and long mobile feelers identify Thrum.
    m=reclamation['shell']('Spitter',113,return_mesh=True)
    strap(m,'YardDuck',[(-10,-24,66),(-13,-22,78),(-16,-12,86),(-16,0,89),(-16,13,86),(-13,24,73)],5)
    m.paint('BootLeather').ellipsoid((-13,-25,64),(9,4.2,10.5),24,12)
    for s in (-1,1):
        points=[(43,s*9,74),(49,s*12,88),(58,s*19,99),(68,s*28,105),(74,s*34,102)]
        for i in range(4):m.paint('Carapace').beam(points[i],points[i+1],2.1-.37*i,16,.78)
        m.paint('ResinLight').ellipsoid(points[-1],(2.2,2,3.4),18,10)
    m.save('SM_ThrumGuide')


def generate():
    for name,style in [('WatchRifleman','helmet'),('WatchScout','patrol'),('Contact','yard'),('KitVenn','hood')]:
        human(name,style)
    friends()
    reclamation['walker']();reclamation['walker'](yard=True)


if __name__=='__main__':
    generate()
    for file in ('manifest.json','mesh-detail.json'):
        path=OUT/file;data=json.loads(path.read_text())
        if file=='manifest.json':
            data['meshes']=sorted(p.name for p in OUT.glob('*.obj'))
            data['textures']=sorted(p.name for p in OUT.glob('*.png'))
        else:data.update(STATS)
        path.write_text(json.dumps(data,indent=2))
