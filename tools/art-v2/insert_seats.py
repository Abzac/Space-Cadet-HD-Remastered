"""Registration of the inserts on the restored 4x playfield.

Local coordinates are texels relative to the original DAT sprite origin.
The old hit / illumination masks include bits of adjacent hardware and
aren't reliable outlines for the glass. Both states share these seats.
"""
import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates

# Centre and radii at the outside of the bezel, including the three small
# lenses set into raised metal cups (125..127).
ROUND = {
    115: (27,22.5,20.5,20.6),
    125: (16.5,11,12.4,9.3), 126: (20,13.4,11.3,9.6), 127: (17.5,19.5,13,13),
    128: (20.5,12,13.7,10.8), 129: (21,16,14.4,11.8), 130: (21,11.5,13.7,10.8),
    131: (22.5,18.5,17,14.6), 132: (22.5,18.5,16.3,14), 133: (21.5,15.5,16,13.6),
    134: (23.5,22,18.9,18.8), 136: (22,22,20.0,20.0),
    137: (19,15,13.5,9.7), 138: (11.8,14,11.4,9.7),
    149: (19.5,12.5,15.5,12.3), 150: (20,15.5,15.5,12.5), 151: (18.5,14,15.5,12.7),
    164: (22,18.5,16.4,13.9), 165: (23.5,18.5,16.3,14.6),
    166: (23.5,17.5,16.3,14.6), 167: (20.5,21.5,16.3,14.6),
    169: (19,13.5,14,11.5), 170: (21,13.5,14,11.5),
    171: (20.5,15.5,14,11.5), 172: (21.5,13.5,14.2,11),
    176: (17.8,13,13.8,11), 177: (14,11.7,13.7,11.4), 178: (19,13,14,10.7),
    182: (21.5,22.5,16.7,14.9), 183: (22,19.5,16.7,14.9), 184: (23.2,17.5,16.5,16),
    185: (17.5,16.5,14.5,12), 186: (19.5,15.5,14.5,12), 187: (18.5,13,14.5,12),
    188: (19,12.5,14,11.6), 189: (21.5,15,14.3,11.6), 190: (19,17,14.6,12),
    191: (20.5,18.5,15.6,13),
    230: (23.5,30,18.5,18.8), 231: (27,30,18.5,18.8),
}

# The outer rail is a separate surface. Place its arrows on the dark deck
# outside the red trim, including the pair between the two upper screws.
TRIANGLE = {
    116: ((8,19),(27,5),(44,31)),
    119: ((11.5,26.5),(40.5,8.5),(37.5,41.5)),
    122: ((7.5,28.5),(17.5,8.5),(31.5,28.5)),
    143: ((50.5,7.5),(43.5,49.5),(9.5,31.5)),
    144: ((43.5,50.5),(9.5,34.5),(48.5,6.5)),
    147: ((44.5,8.5),(31.5,45.5),(12.5,5.5)),
    148: ((19.5,45.5),(6.5,7.5),(40.5,5.5)),
    161: ((9,14),(34.5,31.5),(7,42)),
    162: ((9,9.5),(35,31.5),(8,40.5)),
    163: ((6.5,8.5),(32.5,31.5),(3.5,41.5)),
    192: ((53.5,7.5),(45.5,51.5),(11.5,33.5)),
    217: ((30.5,21.5),(10.5,32.5),(5.5,7.5)),
    218: ((8.5,4.5),(37.5,11.5),(20.5,22.5)),
    219: ((27.5,25.5),(9.5,9.5),(37.5,15.5)),
    220: ((12.5,7.5),(40.5,7.5),(32.5,20.5)),
    221: ((33.5,8.5),(34.5,21.5),(10.5,13.5)),
    222: ((21,27.5),(5.5,22),(25,6)),
    223: ((34,8.5),(26,30.5),(8,18.5)),
    225: ((13.5,2.5),(41.5,4.5),(19.5,17.5)),
    226: ((10.5,6.5),(33.5,12.5),(10.5,20.5)),
}
for base in (116,119,122):
    TRIANGLE[base+1] = TRIANGLE[base+2] = TRIANGLE[base]

# Projected corners, clockwise from the upper left end. In the DAT camera
# plane at Z = .925 each band is .315 world units across, measured normal
# to its long edges. The short faces follow the local rail tangents.
BAND = {
    173: ((6.5,35.9),(70.3,1.8),(73.7,25.7),(9.5,60.2)),
    174: ((5.6,37.1),(66.9,4.3),(70.1,25.8),(8.4,59)),
    175: ((8.2,24.7),(63.1,1.4),(65.9,19.8),(10.8,43.4)),
    193: ((5.3,25.8),(61.2,2.9),(64.8,19.1),(8.7,42.2)),
    194: ((2.8,34.4),(43.3,3.5),(50.8,18.5),(10.2,49.7)),
    195: ((9.2,37.7),(45.3,6.8),(59.7,15.2),(23.8,46.3)),
    139: ((15,3.2),(77.9,25.6),(72.1,40.4),(9,17.8)),
    140: ((6.7,3.5),(73.5,8.5),(74.5,23.5),(7.3,18.5)),
    141: ((8.7,23.2),(66.5,2.8),(73.5,16.5),(15.4,37.1)),
    142: ((8.8,33.6),(50.8,4.7),(63.2,15.3),(21.2,44.4)),
}

# The original openings extend past the edges of several moving sprites.
# Register the fixed black seats to the ends of the guide rails, separately
# from the projected glass. A continuous contour keeps speckled brass and
# the red trim from being mistaken for remnants of the printed lens.
RECESS = {
    173: ((4,36),(79,-7),(81,21),(8,63)),
    174: ((3,38),(74,2),(78,25),(7,62)),
    175: ((6,23),(69,-7),(72,16),(10,45)),
    193: ((3,26),(65,0),(70,18),(7,44)),
    194: ((-8,35),(13,17),(31,5),(43,0),(54,19),(5,56)),
    195: ((6,43),(45,4),(64,14),(21,53)),
    139: ((11,1),(83,23),(74,46),(3,18)),
    140: ((3,-1),(78,4),(77,27),(4,18)),
    141: ((6,23),(68,-2),(78,17),(13,41)),
    142: ((6,34),(48,0),(57,2),(69,12),(21,49)),
}


# Projected borders of the two fuel inserts beneath the curved violet lip.
# Their old DAT footprints contain the bracket and part of the adjacent cup.
FUEL = {
    256: ((18,33),(81.5,1.3),(94.6,26.8),(28,59)),
    257: ((3,26),(68.5,2.0),(82.2,24.9),(16,53.0)),
}


def edge_distances(x, y, corners):
    """Signed distances, positive inside, for either winding order."""
    centre = corners.mean(axis=0)
    for a,b in zip(corners, np.roll(corners, -1, axis=0)):
        e = b-a
        normal = np.array([-e[1],e[0]]) / np.linalg.norm(e)
        if normal @ (centre-a) < 0:
            normal *= -1
        yield normal[0]*(x-a[0]) + normal[1]*(y-a[1])


def front_edge(gid, x, y):
    """Signed clearances in 4x texels for partly covered apertures.

    Use the actual leading edges of the steel chute and the red return rail
    instead of the jagged depth samples on the lower-resolution DAT grid.
    """
    if 116<=gid<=118:
        return np.interp(y,[10,18,19.5,23,28],[43,31.5,30,30,26])-x
    if gid==136:
        # Right edge of the red divider at the new socket origin.
        return x-np.interp(y,[0,4,8,12,16,24,32,44],[.5,3.8,5.6,6.6,7.3,8.0,8.7,9.8])
    if gid==187:
        return np.interp(x,[0,7,17,25,36],[12.5,14.4,19.3,22.8,27.8])-y
    if gid==256:
        return x-np.interp(y,[19,25,32,40,47,56,64],[22,25.4,27.9,30,31.3,32.2,32.6])
    if gid==257:
        return np.interp(x,[0,8,15,23,29,35,41],[19,23.3,27.4,32.6,37.1,42.6,49.5])-y
    return None


def flame_edge(board, seat, gid):
    """Continue the cyan stripe behind the two lamps over the painted flame.

    Sample the intact transverse profiles just above and below each old
    black socket. Only replace the arc facing the stripe, before the new
    glass is laid down. Coordinates are local to the DAT lamp rectangle.
    """
    x,y=seat
    # Row and centre of the printed stripe at the two ends of each repair.
    top,xt,bottom,xb = {164:(0,19.6,29,3.9),165:(2,13.6,26,1.3)}[gid]
    cx,cy,rx,ry=ROUND[gid]
    area=(x-6,y,x+30,y+36)
    src=np.array(board.crop(area),dtype=float)
    yy,xx=np.indices(src.shape[:2],dtype=float)
    v=np.clip((yy-top)/(bottom-top),0.,1.)
    # The upper stripe turns slightly as it slopes past the lens.
    along=xt+(xb-xt)*v-(1.4 if gid==164 else 0)*4*v*(1-v)
    def profile(row,at):
        return np.stack([map_coordinates(c,[np.full_like(yy,row),xx-along+at],
                                        order=1,mode='nearest') for c in src.transpose(2,0,1)],axis=2)
    line=profile(top,xt)*(1-v[...,None])+profile(bottom,xb)*v[...,None]
    near=np.hypot((xx-6+.5-cx)/rx,(yy+.5-cy)/ry)
    amount=np.clip((1.36-near)*6,0,1)*np.clip((v*(1-v))*12,0,1)
    amount*=np.clip((cx+5-xx)/4,0,1)
    board.paste(Image.fromarray(np.uint8(src+(line-src)*amount[...,None]+.5)),area[:2])


def mask_old_ink(board,seat,gid,size):
    # A few yellow prints are polygonal or offset beyond their DAT rectangle.
    # Only the coloured print may become gasket. Never sample outside it.
    x,y=seat
    w,h=size
    pad=4 if gid in (138,172) else 0
    box=(x-pad,y-pad,x+w+pad,y+h+pad)
    plate=np.array(board.crop(box))
    r,g,b=plate.astype(np.float32).transpose(2,0,1)
    ink=(r>35)&(g>33)&(b<g*.63)&(g>r*.68)&(g<r*1.25)
    plate[ink]=[10,12,17]
    board.paste(Image.fromarray(plate),box[:2])


# Depth of the unbroken channel texture above/below each original bridge,
# then the width of each short end fitting, in registered plate texels.
# At the galaxy the two bridges meet the opaque deck at opposite ends.
LAUNCH_MOUNTS = {
    173: (9,  5, 4.0, 7.0),
    174: (4,  8, 4.0, 6.0),
    175: (9,  4, 4.0, 4.5),
    193: (3,  6, 4.0, 4.4),
    194: (11,12, 7.6, 4.0),
    195: (3, 11, 5.3, 4.1),
}

# Distance from each end face to the trim, above and below the window.
# The two lower outside rails stop beyond the original DAT sprite.
GUIDE_JOINTS = {
    173: ((None,None),(10.8,None)),
    174: ((None,None),(None,None)),
    175: ((3.,None),(7.3,None)),
    193: ((3.6,None),(4.1,None)),
    194: ((7.1,4.5),(.1,3.3)),
    195: ((3.3,4.),(.6,.1)),
}


def launch_mount(plate, gid, points, sides, opening, rail):
    """Continue the channel finish up to a narrow seal on each long edge."""
    top,right,bottom,left=sides
    before,after,inner,outer=LAUNCH_MOUNTS[gid]
    yy,xx=np.indices(top.shape,dtype=float)
    a,b,c,d=points
    # Follow the local rail tangent. Only fill the missing strip on the
    # same side of the glass, never pull a corner or a screw across it.
    tangent=(c-b+d-a)*.5
    margin=np.minimum(top,bottom)
    along=left/np.maximum(left+right,1.)
    deck=np.broadcast_to(np.array([16.,17.,23.]),plate.shape)
    outside=np.clip(-np.minimum(left,right)+.5,0,1)*np.clip(opening+.8,0,1)*(1-rail)
    restored=plate+outside[...,None]*(deck-plate)
    for edge,start,stop,sign,clearance in ((top,a,b,-1,before),(bottom,d,c,1,after)):
        direction=stop-start
        normal=np.array([-direction[1],direction[0]])/np.linalg.norm(direction)
        stride=tangent/np.dot(normal,tangent)
        distance=sign*clearance*np.clip(1+edge/(clearance+4),0,1)
        if sign>0 and gid in (173,174,193):
            # At the tangent of an arched opening the wall turns back
            # under the bridge. Follow that curve as it leaves the lip.
            turn=np.clip((along-.32)*3,0,1)
            stride=stride[:,None,None]+(direction/np.linalg.norm(direction))[:,None,None]*turn*1.52
        uv=(yy+distance*stride[1],xx+distance*stride[0])
        material=np.stack([map_coordinates(ch,uv,order=1,mode='nearest')
                           for ch in plate.transpose(2,0,1)],axis=-1)
        # The two lips bordering the galaxy back onto the dark star field.
        if (sign<0 and gid==174) or (sign>0 and gid==175):
            material=np.minimum(material, [48,37,43])
        span=np.minimum(left+inner,right+outer)
        mix=np.clip((edge+clearance+1)/2.0,0,1)*np.clip(span+1.5,0,1)
        mix*=np.clip(.5-edge,0,1)*(1-rail)
        restored+=mix[...,None]*(material-restored)
    # A thin upper gasket and a softer contact shadow below the glass.
    seal=np.minimum.reduce([top+.57,bottom+.86,left+.25,right+.25])
    shadow=np.clip(bottom+2.25,0,1)*np.clip(-bottom,0,1)*np.clip(np.minimum(left,right)+.5,0,1)
    restored*=1-.28*shadow[...,None]*(1-rail[...,None])
    restored+=(np.array([13,15,20])-restored)*(np.clip(seal+.5,0,1)*(1-rail))[...,None]
    # Short brushed collars sit over the red guide ends. A rolled shoulder
    # and a recessed pin stay fixed while the insert lights up.
    v=top/np.maximum(1,top+bottom)
    for end,width,joints in zip((left,right),(inner,outer),GUIDE_JOINTS[gid]):
        for guide,edge in zip(joints,(top,bottom)):
            if guide is None:
                continue
            # Finish only the last few texels of interrupted red trim,
            # allowing the end fitting to hide its seam.
            reach=np.clip((edge+10)/4,0,1)*np.clip(.5-edge,0,1)
            delta=abs(end+guide)
            trim=np.clip(2.54-delta,0,1)[...,None]
            finish=np.array([17,14,18])+trim*[202,-2,-8]
            restored+=(finish-restored)*(reach*np.clip(4.65-delta,0,1))[...,None]
        # The support flares towards the outside rail.
        if joints[0] is not None and joints[0]>width+1:
            width+=np.clip(1.-v*1.65,0,1)*(joints[0]-width+1.6)
        u=-end/width
        contour=np.minimum.reduce([margin+1.05,width+end,.3-end])
        cap=np.clip(contour+.5,0,1)
        luma=np.interp(v,[-.04,.02,.08,.23,.46,.74,.92,1,1.04],
                       [31,137,156,104,75,47,83,60,24])
        luma*=np.clip(.52+1.65*np.minimum(u,1-u),.38,1.)
        pin=np.hypot((u-.5)*width,(top-bottom)*.5)
        luma+=np.exp(-((pin-1.0)/.34)**2)*44-np.exp(-(pin/.66)**2)*48
        steel=np.clip(luma[...,None]*np.array([1.,1.,1.02])+[1,3,7],8,190)
        restored+=cap[...,None]*(steel-restored)
    return np.uint8(np.clip(restored+.5,0,255))


def mount_band(board, seat, gid):
    """Inset each bridge into a narrow graphite carrier on the static plate."""
    x,y = seat
    points = np.float32(BAND[gid])
    pad=26 if gid in LAUNCH_MOUNTS else 10
    lo = np.floor(points.min(0)).astype(int)-pad
    hi = np.ceil(points.max(0)).astype(int)+pad
    box = (x+lo[0], y+lo[1], x+hi[0], y+hi[1])
    plate = np.asarray(board.crop(box), dtype=np.float32).copy()
    yy,xx = np.mgrid[lo[1]:hi[1],lo[0]:hi[0]] + .5
    top,right,bottom,left = edge_distances(xx,yy,points)
    opening = np.minimum.reduce(list(edge_distances(xx,yy,np.float32(RECESS[gid]))))
    # The short ends seat into both rails. A slim top lip catches light,
    # while the slightly deeper lower edge casts a contact shadow.
    end = np.minimum(left,right)
    frame = np.minimum.reduce([top+1.6,bottom+2.6,end+3.1])
    r,g,b = plate.transpose(2,0,1)
    rail = np.clip((r-2*np.maximum(g,b)-6)/32,0,1)
    if gid in LAUNCH_MOUNTS:
        mounted=launch_mount(plate,gid,points,(top,right,bottom,left),opening,rail)
        board.paste(Image.fromarray(mounted),box[:2])
        return
    alpha = (np.clip(np.maximum(opening,frame)+.5,0,1)*(1-rail))[...,None]
    # Two short end shoes tie the lens to the channel walls. Keep all
    # coloured light inside the aperture, including when it is off.
    cap = np.clip(-end,0,1)*np.clip(end+3,0,1)*np.clip(frame+.5,0,1)
    graphite = np.array([14,15,20]) + 23*np.exp(-((top+1.3)/.65)**2)[...,None]
    graphite = graphite + (cap*(26+26*np.exp(-((top-2)/2.3)**2)))[...,None]
    board.paste(Image.fromarray(np.uint8(plate*(1-alpha)+graphite*alpha+.5)), (box[0],box[1]))
