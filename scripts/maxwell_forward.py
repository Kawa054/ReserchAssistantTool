"""Convert one (theta, I) initial cap to a verifiable ODSAT Maxwell trajectory.

Optional offline tool, requires only mpmath. No solved intermediate state, face
or target position is read. The output carries one checkpoint per whole ring
so double-precision clients can independently reconstruct every strip.
"""
import argparse
import json
from pathlib import Path
import mpmath as mp


def vector(v):
    return tuple(map(mp.mpf, v))


def add(a, b):
    return tuple(x+y for x, y in zip(a,b))


def sub(a, b):
    return tuple(x-y for x, y in zip(a,b))


def mul(a, s):
    return tuple(x*s for x in a)


def dot(a, b):
    return sum(x*y for x, y in zip(a,b))


def cross(a, b):
    x,y,z = a
    u,v,w = b
    return y*w-z*v, z*u-x*w, x*v-y*u


def norm(a):
    return mp.sqrt(dot(a,a))


def unit(a):
    return mul(a,1/norm(a))


def metric(data):
    uv = list(map(vector,data['module_uv']))
    n = len(uv)//6
    period = vector(data['periods'])
    if len(uv)!=6*n or not 3<=n<=128 or min(period)<=0:
        raise ValueError('Expected six rows and positive periods')

    def length(i,j):
        x,y = sub(uv[j%len(uv)],uv[i%len(uv)])
        x += (j//len(uv)-i//len(uv))*period[0]
        y -= mp.nint(y/period[1])*period[1]
        return norm((x,y))

    row = [a for i in range(n) for a in (i,i+n)]
    rim = [length(i,row[(j+1)%(2*n)]) for j,i in enumerate(row)]
    stages = []
    for s,group in enumerate((2,3,4,5,7,6)):
        triples = []
        for i in range(n):
            j = 2*i+(1-s%2)
            dest = group*n+i
            triples.append([length(row[(j+k)%(2*n)],dest) for k in (-1,0,1)])
            row[j] = dest
        stages.append(triples)
    return rim, stages


def initial_cap(data, rim):
    n = len(rim)//2
    diagonals = [(2*i,(2*i+2)%(2*n)) for i in range(n)]+[(0,2*i) for i in range(2,n-1)]
    angles = vector(data['theta_rad'])
    halves = vector(data['I'])
    if len(angles)!=2*n-3 or len(halves)!=len(angles) or min(halves)<=0:
        raise ValueError('Expected 2N-3 angles and positive half-lengths')
    key = lambda a,b: (min(a,b),max(a,b))
    lengths = {key(i,(i+1)%(2*n)):d for i,d in enumerate(rim)}
    folds = {}
    for (i,j),angle,h in zip(diagonals,angles,halves):
        lengths[key(i,j)] = 2*h
        folds[key(i,j)] = angle
    pose = data['pose']
    ex = unit(vector(pose['axis_x']))
    z = vector(pose['axis_z'])
    ez = unit(sub(z,mul(ex,dot(ex,z))))
    origin = vector(pose['origin'])
    points = {0:origin,1:add(origin,mul(ex,rim[0]))}

    def attach(a,b,c,normal):
        edge = sub(points[b],points[a])
        d = norm(edge)
        l,r = lengths[key(a,c)],lengths[key(b,c)]
        u = (d*d+l*l-r*r)/(2*d)
        if l*l<=u*u:
            raise ValueError(f'Degenerate cap triangle {a,b,c}')
        axis = unit(edge)
        points[c] = add(points[a],add(mul(axis,u),mul(cross(normal,axis),mp.sqrt(l*l-u*u))))

    attach(0,1,2,ez)
    faces = [(2*i,2*i+1,(2*i+2)%(2*n)) for i in range(n)]+[(0,2*i,2*i+2) for i in range(1,n-1)]
    neighbor = {(a,b):c for tri in faces for a,b,c in (tri,tri[1:]+tri[:1],tri[2:]+tri[:2])}
    todo = [(2,0,ez)]
    while todo:
        a,b,normal = todo.pop()
        angle = folds[key(a,b)]
        axis = unit(sub(points[b],points[a]))
        normal = add(mul(normal,mp.cos(angle)),mul(cross(axis,normal),mp.sin(angle)))
        c = neighbor[b,a]
        attach(b,a,c,normal)
        todo.extend((x,y,normal) for x,y in ((a,c),(c,b)) if key(x,y) in folds)
    return [points[i] for i in range(2*n)]


def solve(data):
    digits, rings = data['digits'], data['rings']
    if not 32<=digits<=1000 or not 1<=rings<=128:
        raise ValueError('Unsupported precision or iteration count')
    with mp.workdps(digits):
        rim,stages = metric(data)
        row = initial_cap(data,rim)
        initial = row.copy()
        as_float = lambda coords: [list(map(float,v)) for v in coords]
        checkpoints = []
        lowest = mp.inf
        worst = mp.mpf(0)
        for t in range(rings):
            for s,triples in enumerate(stages):
                for i,(left,middle,right) in enumerate(triples):
                    j = 2*i+(1-s%2)
                    x,y,z = row[j-1],row[j],row[(j+1)%len(row)]
                    # Work in the oriented frame of the outer chord XZ.
                    axis = unit(sub(z,x))
                    d = norm(sub(z,x))
                    v = sub(y,x)
                    along = dot(v,axis)
                    w = sub(v,mul(axis,along))
                    b = norm(w)
                    transverse = unit(w)
                    u = (left*left-right*right+d*d)/(2*d)
                    v0 = (left*left+dot(v,v)-middle*middle-2*u*along)/(2*b)
                    h2 = left*left-u*u-v0*v0
                    if h2<=0:
                        raise ValueError(f'No regular intersection at ring {t+1}, stage {s+1}, cell {i}')
                    h = mp.sqrt(h2)
                    lowest = min(lowest,h)
                    p = add(x,add(mul(axis,u),sub(mul(transverse,v0),mul(cross(axis,transverse),h))))
                    for center,r in zip((x,y,z),(left,middle,right)):
                        worst = max(worst,abs(norm(sub(p,center))-r))
                    row[j] = p
            checkpoints.append(as_float(row))
        gap = max(norm(sub(a,b)) for a,b in zip(initial,row))
        result = dict(module_uv=as_float(data['module_uv']),periods=list(map(float,data['periods'])),
                      boundary0=as_float(initial),checkpoints=checkpoints)
        report = dict(rings=rings,digits=digits,minimumHeight=float(lowest),
                      maxEdgeResidual=mp.nstr(worst,12),seam=mp.nstr(gap,14))
        return dict(system='maxwell',steps=rings,parameters=dict(N=len(row)//2,material=result),forward=report)


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input',type=Path)
    parser.add_argument('output',type=Path)
    args = parser.parse_args()
    result = solve(json.loads(args.input.read_text(encoding='utf-8')))
    args.output.write_text(json.dumps(result,separators=(',',':'))+'\n',encoding='utf-8')
    print(args.output, result['forward'])
