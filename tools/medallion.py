#!/usr/bin/env python3
"""The Ephemerides splash medallion: the Sun and the Moon on the arc of the day, an hourglass in the middle, inside the
gold astrolabe ring of the Sculptor Astro Soft family.  tools/medallion.py art/splash/ephemerides.svg"""
import math, random, sys
C=168.0
def ring():
    s=[]
    for i in range(72):
        a=math.radians(i*5); big=i%6==0
        r1=144-(7 if big else (4.5 if i%2==0 else 2.5)); r2=144
        x1,y1=C+r1*math.sin(a),C-r1*math.cos(a); x2,y2=C+r2*math.sin(a),C-r2*math.cos(a)
        s.append(f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="#d9b054" stroke-width="{1.1 if big else 0.7}"/>')
    s.append('<circle cx="168" cy="168" r="150" fill="none" stroke="#d9b054" stroke-width="3"/>')
    s.append('<circle cx="168" cy="168" r="144" fill="none" stroke="#d9b054" stroke-width="0.8"/>')
    s.append('<circle cx="168" cy="168" r="133" fill="none" stroke="#d9b054" stroke-width="1.4"/>')
    for (x,y) in [(168,21),(315,168),(168,315),(21,168)]:
        p=[(x,y-4.2),(x+1.13,y-1.13),(x+4.2,y),(x+1.13,y+1.13),(x,y+4.2),(x-1.13,y+1.13),(x-4.2,y),(x-1.13,y-1.13)]
        s.append('<polygon points="'+' '.join(f'{a:.2f},{b:.2f}' for a,b in p)+'" fill="#d9b054"/>')
    return '\n'.join(s)
def head(extra=''):
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="336" height="336" viewBox="0 0 336 336">
<defs>
 <radialGradient id="sky" cx="50%" cy="45%" r="60%"><stop offset="0" stop-color="#16233b"/><stop offset="1" stop-color="#0b1220"/></radialGradient>
 <clipPath id="inside"><circle cx="168" cy="168" r="132"/></clipPath>
 <radialGradient id="sun" cx="45%" cy="45%" r="60%"><stop offset="0" stop-color="#fbe7a6"/><stop offset="1" stop-color="#d9b054"/></radialGradient>
 <radialGradient id="moon" cx="45%" cy="45%" r="60%"><stop offset="0" stop-color="#f4ead0"/><stop offset="1" stop-color="#d8c79c"/></radialGradient>
 {extra}
</defs>
<circle cx="168" cy="168" r="150" fill="url(#sky)"/>'''
def stars(seed, avoid):
    random.seed(seed); s=[]
    while len(s)<55:
        r=132*math.sqrt(random.random()); a=random.random()*2*math.pi
        x,y=C+r*math.cos(a),C+r*math.sin(a)
        if any(f(x,y) for f in avoid): continue
        s.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{random.choice([0.6,0.6,0.8,1.1])}" fill="#f1e6c8"/>')
    return '\n'.join(s)
def hourglass(cx,cy,h,w,sand_top=0.35,sand_bot=0.55):
    # frame: two plates, three posts; glass: two bulbs
    t,b=cy-h/2,cy+h/2; g=w*0.38; neck=2.2
    s=[]
    bulb=(f'M{cx-g:.1f},{t+7:.1f} C{cx-g:.1f},{cy-h*0.12:.1f} {cx-neck:.1f},{cy-6:.1f} {cx-neck:.1f},{cy:.1f} '
          f'C{cx-neck:.1f},{cy+6:.1f} {cx-g:.1f},{cy+h*0.12:.1f} {cx-g:.1f},{b-7:.1f} L{cx+g:.1f},{b-7:.1f} '
          f'C{cx+g:.1f},{cy+h*0.12:.1f} {cx+neck:.1f},{cy+6:.1f} {cx+neck:.1f},{cy:.1f} '
          f'C{cx+neck:.1f},{cy-6:.1f} {cx+g:.1f},{cy-h*0.12:.1f} {cx+g:.1f},{t+7:.1f} Z')
    s.append(f'<clipPath id="glass"><path d="{bulb}"/></clipPath>')
    s.append(f'<path d="{bulb}" fill="#1c2a44" fill-opacity="0.85"/>')
    # sand top: region of top bulb below level
    ytop=t+7+(cy-t-7)*(1-sand_top)-4
    s.append(f'<g clip-path="url(#glass)"><rect x="{cx-g}" y="{ytop:.1f}" width="{2*g}" height="{cy-ytop:.1f}" fill="#e8cf8a"/>')
    # sand bottom: a mound
    ybot=b-7-(b-7-cy)*sand_bot
    s.append(f'<path d="M{cx-g:.1f},{b-7:.1f} L{cx-g:.1f},{ybot+10:.1f} Q{cx:.1f},{ybot-8:.1f} {cx+g:.1f},{ybot+10:.1f} L{cx+g:.1f},{b-7:.1f} Z" fill="#e8cf8a"/>')
    s.append(f'<line x1="{cx}" y1="{cy}" x2="{cx}" y2="{ybot+1:.1f}" stroke="#e8cf8a" stroke-width="1"/></g>')
    s.append(f'<path d="{bulb}" fill="none" stroke="#f1e6c8" stroke-width="1.1" stroke-opacity="0.9"/>')
    # highlight
    s.append(f'<path d="M{cx-g+4:.1f},{t+12:.1f} C{cx-g+4:.1f},{cy-h*0.16:.1f} {cx-7:.1f},{cy-10:.1f} {cx-5:.1f},{cy-4:.1f}" fill="none" stroke="#ffffff" stroke-opacity="0.25" stroke-width="1.5"/>')
    # frame
    pw=w/2+4
    for y in (t,b-7):
        s.append(f'<rect x="{cx-pw:.1f}" y="{y:.1f}" width="{2*pw:.1f}" height="7" rx="1.5" fill="#0b1220" stroke="#d9b054" stroke-width="1.6"/>')
    for x in (cx-pw+4,cx+pw-4):
        s.append(f'<line x1="{x:.1f}" y1="{t+7:.1f}" x2="{x:.1f}" y2="{b-7:.1f}" stroke="#d9b054" stroke-width="2.2"/>')
    return '\n'.join(s)
def sun(x,y,r):
    s=[]
    for i in range(16):
        a=math.radians(i*22.5); L=r+(7 if i%2==0 else 4)
        s.append(f'<line x1="{x+(r+2)*math.cos(a):.1f}" y1="{y+(r+2)*math.sin(a):.1f}" x2="{x+L*math.cos(a):.1f}" y2="{y+L*math.sin(a):.1f}" stroke="#d9b054" stroke-width="{1.4 if i%2==0 else 0.9}"/>')
    s.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="url(#sun)"/>')
    return '\n'.join(s)
def crescent(x,y,r,flip=False):
    """A crescent: the lit disc with a disc of the sky colour over it, shifted; lit on the left when flip."""
    off=r*0.55*(1 if flip else -1)
    return (f'<clipPath id="mc"><circle cx="{x}" cy="{y}" r="{r}"/></clipPath>'
            f'<circle cx="{x}" cy="{y}" r="{r}" fill="url(#moon)"/>'
            f'<g clip-path="url(#mc)"><circle cx="{x+off:.1f}" cy="{y-2:.1f}" r="{r}" fill="#1a2438"/></g>'
            f'<circle cx="{x}" cy="{y}" r="{r}" fill="none" stroke="#d9b054" stroke-width="0.6" stroke-opacity="0.5"/>')

# the Sun and the Moon on the arc of the day (dotted), the horizon below, the hourglass in the middle
sx,sy,mx,my=104,112,232,112
av=[lambda x,y:(x-sx)**2+(y-sy)**2<30**2, lambda x,y:(x-mx)**2+(y-my)**2<26**2, lambda x,y:abs(x-168)<38 and 100<y<250]
out=[head(), '<g clip-path="url(#inside)">', stars(7,av),
 '<path d="M52,150 Q168,40 284,150" fill="none" stroke="#d9b054" stroke-width="0.9" stroke-dasharray="3 3" stroke-opacity="0.8"/>',
 '<line x1="36" y1="262" x2="300" y2="262" stroke="#d9b054" stroke-width="0.8" stroke-opacity="0.6"/>',
 sun(sx,sy,15), crescent(mx,my,17,flip=True),
 hourglass(168,182,140,72), '</g>', ring(), '</svg>']
open(sys.argv[1] if len(sys.argv) > 1 else 'ephemerides.svg','w').write('\n'.join(out))
