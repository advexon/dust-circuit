"""Original cosmetic skins for the four stylized loot meshes.

All shells are visual only. RGB stores linear reflectance and UV2 stores
finish data. Each overlay inherits its host's material and animation mask.
"""
from math import sin, cos, tau

# Reflectance, roughness and metallic response.
GASKET=((.012,.014,.018), .69, .11)
INK=((.026,.031,.036), .45, .22)
IRON=((.065,.078,.089), .35, .71)
ZINC=((.228,.244,.248), .33, .80)
SATIN=((.38,.39,.37), .29, .82)
WHITE=((.64,.607,.49), .47, .11)
GOLD=((.71,.32,.034), .44, .22)
TOBACCO=((.205,.098,.041), .47, .34)
PETROL=((.026,.109,.111), .46, .26)
MINT=((.066,.384,.337), .42, .18)
MOSS=((.094,.119,.069), .48, .16)
RED=((.50,.047,.020), .41, .23)
OCHRE=((.325,.155,.038), .42, .42)


class Shell:
    def __init__(self):
        self.faces=[]
        self.moving=True

    def tri(self,a,b,c,finish):
        self.faces.append(((a,c,b),finish,self.moving))

    def quad(self,a,b,c,d,finish):
        self.tri(a,b,c,finish)
        self.tri(c,d,a,finish)

    def loft(self,axis,centre,sections,finish,edge=None):
        # Cyclic, right-handed sections. Only the edges are brighter than the enamel.
        def world(z,x,y):
            p=[0.]*3
            for i,val in enumerate((z,x,y)):
                k=(axis+i)%3
                p[k]=centre[k]+val
            return tuple(p)
        loops=[[world(z,x,y) for x,y in outline] for z,outline in sections]
        for a,b in zip(loops,loops[1:]):
            face=edge if edge and (a is loops[0] or b is loops[-1]) else finish
            for i in range(len(a)):
                self.quad(a[i-1],a[i],b[i],b[i-1],face)
        for loop in [loops[0][::-1],loops[-1]]:
            for i in range(1,len(loop)-1):
                self.tri(loop[0],loop[i],loop[i+1],finish)

    def panel(self,centre,size,finish,axis=0,cut=1.1,bevel=.32):
        # Rolled edges around a clipped, eight-corner outline.
        a,b,h=[size[(axis+i)%3]*.5 for i in (1,2,0)]
        cut=min(cut,.72*a,.72*b)
        bevel=min(bevel,h*.59,cut*.71)
        def shape(t):
            x,y=a-t,b-t
            c=cut-t*.5
            return ((x,-y+c),(x,y-c),(x-c,y),(-x+c,y),
                    (-x,y-c),(-x,-y+c),(-x+c,-y),(x-c,-y))
        if bevel:
            seq=[(-h,shape(bevel)),(bevel-h,shape(0)),(h-bevel,shape(0)),(h,shape(bevel))]
        else:
            seq=[(-h,shape(0)),(h,shape(0))]
        self.loft(axis,centre,seq,finish,IRON if bevel and finish==INK else None)

    def disc(self,centre,radius,height,finish,axis=0,n=12,bevel=.12):
        bevel=min(bevel,radius*.3,height*.28)
        def rim(r):
            return [(r*cos((i+.5)*tau/n),r*sin((i+.5)*tau/n)) for i in range(n)]
        h=height*.5
        sections=[(-h,rim(radius)),(h,rim(radius))]
        if bevel:
            sections=[(-h,rim(radius-bevel)),(-h+bevel,rim(radius)),
                      (h-bevel,rim(radius)),(h,rim(radius-bevel))]
        self.loft(axis,centre,sections,finish)

    def stud(self,centre,axis=1,scale=1.):
        self.disc(centre,.68*scale,.52*scale,SATIN,axis,6,0)
        self.disc(centre,.32*scale,.57*scale,INK,axis,6,0)

    def chevrons(self,x,y,z,finish):
        # Stamped team stripes, readable from behind.
        for i in range(3):
            p=x+i*2.43
            a,b,c,d=[(p+u,y,z+v) for u,v in ((0,0),(1.26,0),(3.41,4.41),(2.15,4.41))]
            if y>0:self.quad(d,c,b,a,finish)
            else:self.quad(a,b,c,d,finish)

    def tag(self,x,y,z,number,scale=1.):
        # Enamel serial plaques face the driving camera.
        self.panel((x,y,z),(.68,11*scale,6*scale),INK,cut=.52,bevel=.11)
        for digit,offset in ((0,-1.93),(number,1.93)):
            segments=((0,1.87,2.8,.52),(1.17,.95,.51,1.58),(1.17,-.95,.51,1.58),
                      (0,-1.87,2.8,.52),(-1.17,-.95,.51,1.58),(-1.17,.95,.51,1.58),(0,0,2.8,.51))
            for i in ((0,1,2,3,4,5),(1,2),(0,1,6,4,3),(0,1,2,3,6),(5,6,1,2))[digit]:
                u,v,w,h=segments[i]
                yy,zz=y-(offset+u)*scale,z+v*scale
                self.quad(*[(x-.40,yy+dy*w*scale,zz+dz*h*scale)
                           for dy,dz in ((.5,-.5),(-.5,-.5),(-.5,.5),(.5,.5))],WHITE)

    def base(self,pod=False):
        self.moving=False
        radius=25 if pod else 16.8
        for z,r,h,skin in ((1,.99,1.9,GASKET),(2.12,1.,.66,ZINC),(3.55,.97,2.11,INK),
                           (5.37,.79,1.87,IRON),(7.33,.75,1.63,GASKET)):
            self.disc((0,0,z),radius*r,h,skin,2,20)
        for i in range(8):
            a=tau*i/8
            self.stud((radius*.88*cos(a),radius*.88*sin(a),4.77),2,1.17)
        self.moving=True

    def cowl(self,x,z,width,length,height,colour,number,accent):
        # Layered exterior with a recessed badge and slim service slots.
        self.panel((x,0,z),(length,width,height),INK,cut=4,bevel=.78)
        rear=x-length*.5
        self.panel((x+.6,0,z+1.),(length-3,width+1.4,height-.6),colour,cut=3.75,bevel=.62)
        self.panel((rear-.41,0,z),(1.01,width-3,height-3.4),IRON,cut=3)
        self.tag(rear-.94,0,z+.9,number,1.11)
        for dz in (-5,-6.55):
            self.panel((rear-1,0,z+dz),(.4,width*.46,.88),GASKET,cut=.27,bevel=0)
        for s in (-1,1):
            self.stud((rear-.97,s*(width*.5-4.8),z+3.5),0,1.16)
            self.stud((rear-.97,s*(width*.5-4.8),z-3.5),0,1.16)
            y=(width*.5+.71)*s
            self.chevrons(rear+4,y,z-1.,accent)
            for dx in (-.31,.35):
                self.stud((x+dx*length,y,z+height*.26),1,1.2)
            self.panel((x,y,z-height*.21),(length-5,.57,.97),IRON,1,.26,0)
        for dx in (-.18,.16):
            self.panel((x+dx*length,0,z+height*.5+1.02),(1.64,width-8,.86),IRON,1,.34,.11)

    def standard(self):
        self.base()
        self.cowl(-17.4,30.,30.8,29.2,30.,TOBACCO,1,GOLD)
        self.panel((5,0,26),(15.6,26.2,23),IRON,cut=4.)
        self.panel((9,0,26),(8.1,26.8,23.7),INK,cut=3.)
        self.panel((11,0,26),(1.58,27.5,24.4),OCHRE,cut=3.8)
        for s in (-1,1):
            self.panel((-14,s*16.32,30),(6,.68,10),INK,1,1.3)
            for z in range(26,35,2):
                self.panel((-14,s*16.71,z),(4.9,.4,.65),ZINC,1,.22,0)
            self.panel((-3.4,s*14.7,29),(3.8,2.5,17.5),IRON,1,1.)
            self.stud((-3.4,s*15.98,29),1,1.74)
        self.panel((-17.,0,17.2),(35,22.,9),IRON,cut=2.3)
        self.disc((22,0,25.1),8.51,8,IRON,0,20,.53)
        self.disc((35.9,0,25.1),7.58,2.6,INK,0,20,.31)
        for x in (19,22,25):
            self.disc((x,0,25.1),8.96,.9,ZINC,0,20,.13)

    def repeater(self):
        self.base()
        self.cowl(-42.,36.9,30.,25.5,35.5,PETROL,2,MINT)
        self.panel((-3.6,0,46.3),(54,26.6,10.4),IRON,cut=2.8,bevel=.51)
        self.panel((-4.5,0,48.3),(45,26.9,7.3),INK,cut=2.4)
        for i in range(7):
            self.panel((-23.8+6.3*i,0,49.4),(3.05,27.8,6.9),IRON,cut=2.1,bevel=.63)
        self.panel((27,0,38.5),(23.7,28.9,28.5),IRON,cut=4.7,bevel=.93)
        self.panel((26.4,0,39.1),(17.7,30,28.5),PETROL,cut=4.2,bevel=.82)
        self.panel((35.6,0,38.5),(1.48,29.2,28.7),MINT,cut=4.4)
        self.panel((-3.7,0,23),(53,27,9.1),INK,cut=2)
        for side in (-1,1):
            self.panel((-4.5,side*13.32,37.1),(39.8,1.1,7.68),GASKET,1,1)
            for i in range(7):
                self.panel((-21+5.3*i,side*13.96,37.1),(2.46,.84,5.25),ZINC,1,.92,.18)
            for dz in (-1.97,.06,2.09):
                self.panel((26,side*15.14,40+dz),(12,.64,1.22),INK,1,.41,.11)
            for dx in (20,32):
                for dz in (-7.4,7.4):
                    self.stud((dx,side*15.15,39.3+dz))
        self.disc((42.,0,42.3),8.7,6.5,IRON,0,20,.62)
        self.disc((46.4,0,42.3),7.7,2.35,ZINC,0,20,.26)
        self.disc((50.6,0,42.3),7.4,2.5,INK,0,20,.34)

    def scatter(self):
        self.base()
        self.cowl(-26.2,25.9,25.5,27.8,24.5,MOSS,3,WHITE)
        self.panel((3.6,0,29),(21,24.6,25.7),IRON,cut=2.7)
        self.panel((17.,0,26.7),(25.3,23.,19.4),MOSS,cut=3.1)
        self.panel((4.3,0,38.2),(20,16.4,19.1),INK,cut=2.8)
        for x in (15.,21.,27.):
            self.panel((x,0,26.7),(3.1,24.1,20.2),IRON,cut=3.2)
        for s in (-1,1):
            for n in range(5):
                self.panel((3.4,8.23*s,39+n*1.52),(15,.66,.69),ZINC,1,.24,0)
            for y,r,material in ((18.,6.41,INK),(18.8,5.1,ZINC),(19.5,3.93,RED),(20,2.14,GASKET)):
                self.disc((-4.7,s*y,22.43),r,1.27,material,1,18,.22)
            self.stud((-4.7,s*20.66,22.43),1,1.34)

    def pod(self):
        self.base(True)
        self.panel((0,0,14.8),(40.4,42,10.1),INK,cut=2.4)
        for s in (-1,1):
            y=13*s
            # Matching paired cases. Mark the outer cheeks in amber and ivory.
            self.panel((-16.7,y,31),(26.6,24.6,25.6),IRON,cut=5.8,bevel=.67)
            self.panel((-16.3,y,31),(20.7,25.6,27.6),INK,cut=4.9,bevel=.73)
            self.tag(-30.15,y,31,4,1.18)
            self.panel((7,y,31),(23.9,25.2,26.7),OCHRE,cut=5.1,bevel=.81)
            for x in (-24.,-7.,-2.,15.):
                self.panel((x,y,31),(1.89,25.94,28.4),ZINC if x==-2 else IRON,cut=5.8)
            for x in (20.,29.,37.):
                self.disc((x,y,31),12.61,3.55,IRON,0,22,.33)
            self.disc((40.5,y,31),12.52,2.2,ZINC,0,22,.36)
            for dz in (-5.2,5.2):
                self.stud((-30.16,y+6,31+dz),0)
                self.stud((-30.16,y-6,31+dz),0)
            self.chevrons(1,s*25.75,29.,WHITE)
            for i in range(4):
                self.panel((-16.3,s*26,28.6+i*2.05),(11,.66,1.05),IRON,1,.32,.12)
        self.panel((-2.,0,43.2),(54.,6.3,3.05),INK,cut=1.)
        for x in range(-24,24,8):
            self.stud((x,0,44.8),2,1.21)


def cladding(name):
    shell=Shell()
    {"SM_Standard":shell.standard,"SM_Repeater":shell.repeater,
     "SM_Scatter":shell.scatter,"SM_Launcher":shell.pod}[name]()
    return shell.faces
