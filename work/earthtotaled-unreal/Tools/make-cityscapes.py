"""Original architecture for the old rail cities. Dimensions below are in metres."""
import json
import math
from meshkit import Mesh, OUT, STATS, unit


def cm(point):
    return tuple(v * 100 for v in point)


def box(m, material, center, size, yaw=0):
    m.paint(material).box(cm(center), cm(size), yaw, bevel=0)


def panel(m, material, points):
    m.paint(material).face([cm(p) for p in points])


def pole(m, material, start, end, radius, taper=1):
    m.paint(material).beam(cm(start), cm(end), radius * 100, 16, taper)


def roof(m, material, x, y, z, width, depth, rise):
    for side in (-1, 1):
        points = [(x, y-depth/2, z+rise), (x+side*width/2, y-depth/2, z),
                  (x+side*width/2, y+depth/2, z), (x, y+depth/2, z+rise)]
        panel(m, material, points if side == 1 else points[::-1])
        panel(m, material, points[::-1] if side == 1 else points)


def turned(m, x, y, profile, material, segments=48):
    """A hollow revolved wall with smooth normals and metre-scaled texture coordinates."""
    for (r, z), (rr, zz) in zip(profile, profile[1:]):
        for i in range(segments):
            a, b = math.tau*i/segments, math.tau*(i+1)/segments
            points = [(x+s*math.cos(t), y+s*math.sin(t), h) for s,h,t in
                      ((r,z,a),(r,z,b),(rr,zz,b),(rr,zz,a))]
            normals = [unit(((zz-z)*math.cos(t),(zz-z)*math.sin(t),r-rr)) for t in (a,b,b,a)]
            m.paint(material).face([cm(p) for p in points],
                [(r*a/2,z/2),(r*b/2,z/2),(rr*b/2,zz/2),(rr*a/2,zz/2)], normals)


def base(m, width, depth):
    # The door, field and public apron all meet the terrain at the same grade.
    box(m, 'Concrete', (0,0,-.51), (width,depth,1.12))


def tower(kind):
    m = Mesh()
    if kind == 'Broadcast':
        tiers = [(12.2,10.1,0,8),(10,8.8,8,14),(7.6,7.3,14,18)]
        cladding, trim = 'Glass','Plaster'
    elif kind == 'Exchange':
        tiers = [(12.4,10.2,0,5),(11,9.3,5,9),(8.5,7.2,9,12)]
        cladding, trim = 'Brick','Concrete'
    else:
        tiers = [(12.3,10.2,0,5),(11.9,9.8,5,10)]
        cladding, trim = 'DarkMetal','Steel'
    floor = 3.12
    for w,d,start,end in tiers:
        h = (end-start)*floor
        box(m, cladding, (0,0,start*floor+h/2), (w,d,h))
        for f in range(start,end):
            z = f*floor
            box(m, trim, (0,0,z+.18), (w+.25,d+.25,.36))
            for sign in (-1,1):
                for j in range(4):
                    x=(j-1.5)*w/4.7
                    mat='DarkMetal' if kind=='Broadcast' else 'Glass'
                    box(m,mat,(x,sign*(d/2+.03),z+1.73),(w*.155,.09,1.88))
                for j in range(3):
                    y=(j-1)*d/3.7
                    box(m,'Glass' if kind!='Broadcast' else 'DarkMetal',
                        (sign*(w/2+.025),y,z+1.73),(.08,d*.19,1.88))
        for sign in (-1,1):
            for j in (-1,0,1):
                box(m,trim,(j*w*.43,sign*(d/2+.13),start*floor+h/2),(.17,.28,h))
        box(m,trim,(0,0,end*floor-.10),(w+.55,d+.55,.38))
    top=tiers[-1][-1]*floor
    if kind=='Broadcast':
        turned(m,0,0,[(3.3,top),(2.9,top+2.3),(.85,top+6.5)],'Steel',32)
        for dx,dy in ((-1,-1),(-1,1),(1,-1),(1,1)):
            pole(m,'Steel',(dx*2.2,dy*2.2,top+.5),(0,0,top+10),.18)
        pole(m,'Signal',(0,0,top+5),(0,0,top+16),.20,.45)
    elif kind=='Exchange':
        box(m,'Brick',(0,0,top+1.2),(4.9,4.1,2.4))
        roof(m,'Steel',0,0,top+2.4,5.5,4.8,2.3)
    else:
        for x,y in ((-2,-1),(2,-1),(0,1.8)):
            pole(m,'DarkMetal',(x,y,top),(x,y,top+2.2),.28)
        turned(m,0,0,[(2.3,top+1.8),(2.3,top+5.3),(.03,top+6.4)],'Rust',32)
    return m


def ribbon_tower():
    m=Mesh()
    for w,d,start,end,shift in ((19.5,12.3,0,6,0),(15,10.7,6,9,-1.9)):
        box(m,'Concrete',(shift,0,(start+end)*1.6),(w,d,(end-start)*3.2))
        for f in range(start,end):
            z=f*3.2+1.72
            for s in (-1,1):
                box(m,'Glass',(shift,s*(d/2+.03),z),(w-.8,.12,1.98))
                box(m,'Glass',(shift+s*(w/2+.02),0,z),(.1,d-.55,1.98))
                for k in range(8):
                    box(m,'Steel',(shift+(k-3.5)*(w-.6)/8,s*(d/2+.14),z),(.10,.19,1.99))
                box(m,'DarkMetal',(shift,s*(d/2+.12),z-.99),(w,.31,.16))
            box(m,'Concrete',(shift,0,z+1.20),(w+.5,d+.46,.26))
    box(m,'Brick',(6.9,2.6,15),(4.7,5.1,30))
    for i in range(5):
        box(m,'DarkMetal',(6.9,5.19,27+i*.47),(3.25,.14,.21))
    box(m,'Steel',(-4,-1,29.9),(5.6,3.6,2.2))
    return m


def round_tower():
    m=Mesh()
    def band(x,y,rx,ry,z,top,material,a=0,b=40):
        for i in range(a,b):
            angles=[math.tau*i/40,math.tau*(i+1)/40]
            p=[(x+rx*math.cos(t),y+ry*math.sin(t),v) for v,t in
               ((z,angles[0]),(z,angles[1]),(top,angles[1]),(top,angles[0]))]
            ns=[unit((math.cos(t)/rx,math.sin(t)/ry,0)) for t in (angles[0],angles[1],angles[1],angles[0])]
            m.paint(material).face([cm(v) for v in p],normals=ns)
    for f in range(11):
        rx,ry=(9.55,7.55) if f<8 else (8.35,6.5)
        z=f*3.05
        band(0,0,rx,ry,z,z+.64,'Concrete')
        band(0,0,rx-.10,ry-.10,z+.63,z+2.76,'Glass')
        band(0,0,rx,ry,z+2.75,z+3.06,'DarkMetal')
        for i in range(0,40,4):
            a=math.tau*i/40
            box(m,'Steel',(rx*math.cos(a),ry*math.sin(a),z+1.72),(.19,.20,2.17))
        if f in (7,10):
            pts=[(rx*math.cos(math.tau*i/40),ry*math.sin(math.tau*i/40),z+3.07) for i in range(40)]
            panel(m,'Concrete',pts)
    box(m,'Concrete',(-5.6,0,34.3),(4.2,5.8,2.2))
    return m


def podium():
    m=Mesh()
    # The old three floors, front doors and east fire escape fit in the open centre of this wrap.
    box(m,'Brick',(0,9.62,5.76),(21,4.4,11.52))
    box(m,'Brick',(-8.6,.9,5.75),(4.0,13.05,11.5))
    for x in (-9.9,-5.25,0,5.25,9.9):
        if x:
            box(m,'Concrete',(x,-8.8,1.96),(.53,.66,3.92))
    box(m,'Brick',(0,-8.62,7.75),(20.7,.65,7.73))
    for z in (4.1,7.65,11.55):
        box(m,'Concrete',(0,-8.5,z),(21.3,1.25,.39))
    for s in range(7):
        x=(s-3)*2.83
        for z in (5.85,9.36):
            box(m,'Glass',(x,-9.01,z),(2.12,.17,2.30))
            box(m,'Steel',(x,-9.14,z-1.22),(2.39,.34,.18))
    box(m,'DarkMetal',(0,-8.35,3.92),(21.2,2.6,.25))
    box(m,'Concrete',(0,1.15,11.69),(21.4,21.0,.34))
    for y in (-4,-.45,3.1,6.65,10.2):
        for z in (2.5,6.0,9.4):
            box(m,'Glass',(-10.65,y,z),(.16,2.37,2.1))
    return m


def court():
    m=Mesh()
    box(m,'Concrete',(0,-2,-.14),(54,21,.31))
    box(m,'Asphalt',(0,22,-.14),(54,26.8,.31))
    for x in (-22,-15,-8,8,15,22):
        box(m,'Plaster',(x,21,.035),(.11,4.6,.025))
    for x in (-23,23):
        box(m,'Concrete',(x,7.6,.16),(5.3,1.4,.3))
        box(m,'Ground',(x,7.6,.33),(4.9,1,.10))
        for y in (-9.4,16.4):
            for dx in (-.72,.72):
                box(m,'DarkMetal',(x+dx,y,.28),(.13,.48,.51))
            box(m,'Wood',(x,y,.55),(2.4,.62,.14))
    for x in (-17,-7,13):
        box(m,'DarkMetal',(x,-10.5,.045),(.62,.91,.045))
        for j in (-1,0,1):
            box(m,'Steel',(x+j*.15,-10.5,.08),(.035,.68,.028))
    return m


def shed(kind):
    m=Mesh()
    base(m,14,10)
    if kind=='DockLoft':
        # Three street doors open into one continuous warehouse floor.
        box(m,'Brick',(0,4.85,3.6),(14,.35,7.2))
        for x in (-6.82,6.82):
            box(m,'Brick',(x,0,3.65),(.36,10,7.3))
            for y in (-3.2,0,3.2):
                box(m,'Glass',(x+math.copysign(.22,x),y,4.8),(.12,2.1,2.6))
        for x in (-6.75,-2.28,2.28,6.75):
            box(m,'Brick',(x,-4.8,2.9),(.78,.55,5.8))
        box(m,'Brick',(0,-4.78,5.8),(14,.5,2.8))
        for x in (-4.5,0,4.5):
            box(m,'Glass',(x,-5.07,5.8),(3.35,.14,1.55))
            box(m,'Concrete',(x,-5.15,4.98),(3.6,.38,.19))
            roof(m,'Steel',x,0,7.15,4.85,10.45,1.65)
    else:
        for x in (-6,0,6):
            for y in (-4.3,4.3):
                box(m,'Wood',(x,y,2.45),(.32,.32,4.9))
        roof(m,'Canvas' if kind=='GrowersShed' else 'Rust',0,0,4.7,14.5,10.6,2.25)
        box(m,'Wood',(0,4.35,1),(12,.25,2))
        for x in (-5.7,5.7):
            box(m,'Wood',(x,.15,.50),(1.3,4.1,.93))
            for y in (-.9,.65,1.5):
                if kind=='GrowersShed':
                    box(m,'YardDuck',(x,y,1.27),(.96,.73,.54))
                else:
                    pole(m,'Bark',(x-.37,y,.98),(x+.37,y+.1,1.24),.27)
    return m


def generating_station():
    m=Mesh()
    base(m,89,46)
    # Two natural-draft shells remain open to the sky. An empty visitor gallery faces the road.
    for x,y,scale in ((-20,-8,1),(16,-11,.79)):
        shape=[(12.6,3.4),(11.2,7),(9.1,14),(7.3,23),(6.7,31),(6.75,36),(7.25,42),(7.75,45)]
        prof=[(r*scale,z*scale) for r,z in shape]
        turned(m,x,y,prof,'Concrete',64)
        lip,h=prof[-1]
        turned(m,x,y,[(lip+.32,h-.8),(lip+.32,h+.16),(lip-.42,h+.16),(lip-.42,h-2.5)],'Plaster',64)
        for i in range(28):
            a=math.tau*i/28
            for da in (-.085,.085):
                pole(m,'Concrete',(x+12.8*scale*math.cos(a+da),y+12.8*scale*math.sin(a+da),.02),
                     (x+12.6*scale*math.cos(a),y+12.6*scale*math.sin(a),3.56*scale),.25*scale)
        for r,z in (shape[3],shape[5]):
            turned(m,x,y,[(r*scale+.07,z*scale),(r*scale+.06,z*scale+.22)],'DarkMetal',64)
    for wing in (-1,1):
        x=wing*13
        box(m,'Brick',(x,14,3.65),(19,9,7.3))
        box(m,'Steel',(x,14,7.45),(19.7,9.65,.35))
        for i in range(8):
            box(m,'Glass',(x+(i-3.5)*2.25,18.55,4.50),(1.78,.17,2.9))
    for x in (-3,3):
        box(m,'Steel',(x,19,3.05),(.45,.55,6.1))
    box(m,'YardDuck',(0,16,6.25),(8.8,9,.48))
    for i in range(4):
        box(m,'Plaster',(-37+i*3.1,6,3),(2.4,5.8,6))
    return m


def stadium():
    m=Mesh()
    base(m,90,51)
    box(m,'Brick',(0,0,.065),(76.5,27.4,.065))
    for i in range(9):
        box(m,'Moss' if i%2 else 'GreenBlade',((i-4)*7,0,.10),(7,24.8,.045))
    for s in (-1,1):
        box(m,'Plaster',(0,s*13.03,.109),(73.6,.11,.024))
        for y in (-6.3,6.3):
            box(m,'Plaster',(s*26.9,y,.15),(6.05,.19,.04))
        box(m,'Plaster',(s*23.9,0,.15),(.19,12.7,.04))
    for x in (-30,0,30):
        box(m,'Plaster',(x,0,.13),(.22,23,.04))
    for y in (-11.5,11.5):
        box(m,'Plaster',(0,y,.13),(60,.22,.04))
    turned(m,0,0,[(3.9,.15),(3.72,.15)],'Plaster',48)
    for x in (-30.5,30.5):
        for y in (-3.5,3.5):
            box(m,'Plaster',(x,y,1.3),(.16,.16,2.6))
        box(m,'Plaster',(x,0,2.58),(.2,7.2,.18))
    for sign in (-1,1):
        for i in range(9):
            y=sign*(14.1+i*1.04)
            for xc in (-18.9,18.9):
                # Open central vomitories on both sides lead straight onto the pitch.
                box(m,'Concrete',(xc,y,.3+i*.47),(34.3,1.12,.62+i*.94))
                for k in range(6):
                    box(m,('YardDuck','KitTeal','Brick')[(i//3)%3],
                        (xc+(k-2.5)*5.45,y,.78+i*.94),(4.85,.54,.36))
        for x in (-36.8,36.8):
            pole(m,'DarkMetal',(x,sign*22,.1),(x,sign*19,16),.30,.70)
            box(m,'DarkMetal',(x,sign*19,16.4),(5.5,.52,1.65))
            for k in range(5):
                box(m,'Plaster',(x+(k-2)*1.03,sign*18.65,16.4),(.83,.18,1.2))
        for x in (-27,-11,11,27):
            pole(m,'Steel',(x,sign*23,.2),(x,sign*23,11),.18)
            pole(m,'Steel',(x,sign*23,10.9),(x,sign*15.4,9.65),.14)
        for x in (-19,19):
            box(m,'Steel',(x,sign*19.4,9.9),(32,8,.26))
        for x in (-33,-25,-16,-7,7,16,25,33):
            box(m,'Concrete',(x,sign*22.94,3.9),(.54,.68,7.8))
        for x in (-19,19):
            box(m,'KitTeal',(x,sign*23.06,5.85),(34,.22,.77))
        box(m,'KitTeal',(0,sign*22.6,4.6),(8.5,.72,1.15))
        for x in (-3.9,3.9):
            box(m,'Steel',(x,sign*22.6,2.1),(.44,.52,4.2))
    box(m,'DarkMetal',(-38,0,6.5),(.65,10,4.5))
    for y in (-3.6,3.6):
        box(m,'Steel',(-38,y,2.45),(.35,.35,4.9))
        box(m,'YardDuck',(-37.6,y*.54,6.45),(.12,.83,1.75))
    return m


def civic(capitol):
    m=Mesh()
    base(m,71,43)
    stone='CivicStone' if capitol else 'Brick'
    for s in (-1,1):
        x=21*s
        box(m,stone,(x,-3,5.7),(18,20,11.4))
        box(m,'Concrete',(x,-3,11.35),(19,21,.72))
        for i in range(5):
            xx=x+(i-2)*3.35
            for z in (3.25,8):
                box(m,'Glass',(xx,7.10,z),(1.80,.19,2.7))
                box(m,'Concrete',(xx,7.22,z-1.39),(2.17,.38,.17))
    box(m,stone,(0,-4,6.9),(25,19,13.8))
    for x in (-11,-6.6,-2.2,2.2,6.6,11):
        for y in (9,15.8):
            pole(m,'Concrete',(x,y,.12),(x,y,.67),.88)
            pole(m,'CivicStone',(x,y,.65),(x,y,9.28),.61,.81)
            pole(m,'Concrete',(x,y,9.23),(x,y,9.86),.85)
    box(m,'Concrete',(0,11.3,10.3),(26,12.4,1))
    roof(m,'Steel',0,11.1,10.75,26.6,12.8,4.1)
    for y,rev in ((17.4,True),(4.8,False)):
        pts=[(-13.1,y,10.7),(13.1,y,10.7),(0,y,14.8)]
        panel(m,'CivicStone',pts[::-1] if rev else pts)
    box(m,'DarkMetal',(0,5.57,2.25),(3.1,.16,4.5))
    if capitol:
        turned(m,0,-3,[(10.45,13.3),(10.45,15),(8.85,15),(8.85,21),(9.36,21.1),(9.36,21.9)],'CivicStone',64)
        curve=[(9.12*math.cos(a*math.pi/36),21.85+12*math.sin(a*math.pi/36)) for a in range(18)]
        turned(m,0,-3,curve,'KitTeal',64)
        for i in range(24):
            a=math.tau*i/24
            pole(m,'Concrete',(9*math.cos(a),-3+9*math.sin(a),15.1),(9*math.cos(a),-3+9*math.sin(a),21),.27)
            for (r,z),(rr,zz) in zip(curve[::3],curve[3::3]):
                pole(m,'Steel',(r*math.cos(a),-3+r*math.sin(a),z+.06),(rr*math.cos(a),-3+rr*math.sin(a),zz+.06),.085)
        turned(m,0,-3,[(1.8,33.2),(1.8,35.5),(2,35.55),(.22,37.9)],'CivicStone',32)
        pole(m,'Gold',(0,-3,37.8),(0,-3,40.5),.15,.15)
    else:
        box(m,'Brick',(0,-4,17),(7.6,7.2,8))
        for z in (14.2,20.8,22.5):
            box(m,'CivicStone',(0,-4,z),(8.4,8,.47))
        for x in (-3.35,3.35):
            for y in (-7.1,-.9):
                box(m,'Brick',(x,y,21.78),(.68,.68,2.05))
        for z in (21.27,21.66,22.05):
            box(m,'DarkMetal',(0,-4,z),(6.4,6.1,.18))
        for x in (-3.1,3.1):
            box(m,'CivicStone',(x,-.34,17.35),(.32,.22,5.95))
        box(m,'FieldDisplay',(0,-.35,18.1),(3.3,.27,3.3))
        for dx,zz in ((0,18.7),(.55,18.1)):
            box(m,'Plaster',(dx,-.13,zz),(.16 if dx==0 else 1.1,.19,1.25 if dx==0 else .17))
        roof(m,'Steel',0,-4,22.65,8.5,8.1,4.3)
    return m


def exchange():
    m=Mesh()
    base(m,51,34)
    for x in (-15,0,15):
        roof(m,'KitTeal' if x else 'YardDuck',x,-1,6.4,14.8,26,3.6)
        for y in (-12,-3,6,12):
            for side in (-6.6,6.6):
                pole(m,'Wood',(x+side,y,.1),(x+side,y,6.5),.16)
                pole(m,'Wood',(x+side,y,4.7),(x+side*.66,y,7.1),.12)
        for side in (-4.4,4.4):
            for y in (-7,1):
                box(m,'Wood',(x+side,y,.67),(2.5,4.3,1.2))
                for i in (-1,0,1):
                    box(m,'YardDuck',(x+side,y+i*1.26,1.56),(1.66,1,.6))
    return m


def arcade():
    m=Mesh()
    base(m,42,11.8)
    # Adjoining businesses share a service wall. Their public arcade faces the next cross street.
    for i,(x,w,h,wall) in enumerate(((-14,13.8,8.6,'Brick'),(0,14.2,12.2,'Plaster'),(14,13.8,9.5,'Brick'))):
        box(m,wall,(x,-4,h/2),(w,3.1,h))
        for s in (-1,1):
            box(m,wall,(x+s*(w*.5-.16),1.25,1.95),(.32,7.4,3.9))
        box(m,wall,(x,.4,(h+3.95)/2),(w,7.5,h-3.95))
        box(m,'Concrete',(x,.48,4.02),(w+.06,7.8,.24))
        for f in range(2 if i==1 else 1):
            for k in range(4):
                xx=x+(k-1.5)*3.18
                box(m,'Glass' if (k+i)%4 else 'DarkMetal',(xx,4.22,6.15+3.3*f),(2.15,.13,2.25))
                box(m,'Concrete',(xx,4.29,4.97+3.3*f),(2.49,.34,.19))
        box(m,'Concrete',(x,0,h),(w+.3,10.55,.4))
        box(m,wall,(x,4.6,h+.44),(w,.35,.61))
        for k in range(3):
            xx=x+(k-1)*4.2
            box(m,'Wood',(xx,-2.29,1.45),(2.82,.2,2.75))
            for z in (.55,.97,1.40,1.83,2.26):
                box(m,'DarkMetal',(xx,-2.15,z),(2.64,.10,.08))
        box(m,('KitTeal','YardDuck','Rust')[i],(x,4.2,3.7),(w,3.4,.24))
        for xx in (x-w*.44,x+w*.44):
            pole(m,'Steel',(xx,5.45,.06),(xx,5.45,3.6),.125)
    return m


def generate():
    for k in ('Broadcast','Exchange','Mill'):
        tower(k).save('SM_City'+k+'Tower')
    for k in ('GrowersShed','TimberShed','DockLoft'):
        shed(k).save('SM_City'+k)
    for name,build in [('RibbonTower',ribbon_tower),('RoundTower',round_tower),('Podium',podium),('Court',court)]:
        build().save('SM_City'+name)
    for name,model in [('AtomWorks',generating_station()),('Bowl',stadium()),('Capitol',civic(True)),
                       ('RecordsHall',civic(False)),('MarketHall',exchange()),('Arcade',arcade())]:
        model.save('SM_City'+name)


if __name__=='__main__':
    generate()
    for filename,key in [('mesh-detail.json',None),('manifest.json','meshes')]:
        target=OUT/filename
        data=json.loads(target.read_text())
        if key: data[key]=sorted(p.name for p in OUT.glob('*.obj'))
        else: data.update(STATS)
        target.write_text(json.dumps(data,indent=2))
