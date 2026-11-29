"""Original first-person glove and reload props in the existing weapon scale."""
from math import cos, sin, tau
from meshkit import Mesh

glove=Mesh()
glove.paint('Canvas').ellipsoid((-4,-1,-2),(9,4.5,4),18,10)
glove.paint('DarkMetal').torus((-11,-1,-2),4.1,.8,'x',20,7)
glove.paint('Hide').ellipsoid((1,0,0),(6,4,3.8),20,10)
for i in range(4):
    x=3+i*1.6
    glove.paint('Rubber').beam((x,-1.4,1.6),(x+1.8,2.3,2.4-i*.4),1.15,12,.88)
    glove.paint('Hide').beam((x+1.8,2.3,2.4-i*.4),(x+.9,3.8,-.15-i*.45),1,12,.74)
glove.paint('Hide').beam((.6,2,-.5),(3.4,4.3,-2),1.65,14,.70)
glove.save('SM_FieldLoadGlove')
mag=Mesh();mag.paint('DarkMetal').box((0,0,0),(8,3.7,12),bevel=.65)
for x in (-2.2,0,2.2):mag.paint('Steel').box((x,-1.9,.4),(.45,.25,8),bevel=.1)
mag.paint('Rubber').box((0,0,-6.1),(8.5,4.2,1.4),bevel=.3)
mag.paint('Gold').beam((-3,0,6),(3.8,0,6),1.1,14,.7);mag.save('SM_FieldMagazine')
wheel=Mesh();wheel.paint('DarkMetal').beam((-2.7,0,0),(.8,0,0),4.2,28,1)
for i in range(6):
    y,z=2.7*cos(i*tau/6),2.7*sin(i*tau/6)
    wheel.paint('Gold').beam((.6,y,z),(5.2,y,z),1,18,.88)
wheel.paint('Rubber').beam((-4.2,0,0),(-2.6,0,0),2.8,20,1);wheel.save('SM_FieldSpeedloader')
shell=Mesh();shell.paint('Rust').beam((-3,0,0),(4.4,0,0),1.65,20,1)
shell.paint('Gold').beam((-3.6,0,0),(-2.4,0,0),1.84,20,1);shell.save('SM_FieldShell')
