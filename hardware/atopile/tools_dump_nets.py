
import re, sys, collections
src = open(sys.argv[1]).read()
tok = re.compile(r'\s*(\(|\)|"(?:[^"\\]|\\.)*"|[^\s()]+)')
pos = 0
def parse():
    global pos
    out = []
    while True:
        m = tok.match(src, pos)
        if not m:
            return out
        pos = m.end()
        t = m.group(1)
        if t == '(':
            out.append(parse())
        elif t == ')':
            return out
        else:
            if t.startswith('"'):
                t = t[1:-1]
            out.append(t)
tree = parse()[0]
nets = collections.defaultdict(set)
comps = {}
refmap = {}
for node in tree:
    if isinstance(node, list) and node and node[0] == 'footprint':
        props = {c[1]: c[2] for c in node if isinstance(c, list) and c and c[0] == 'property'}
        ref = props.get('Reference')
        addr = props.get('atopile_address', ref).replace('App.', '')
        refmap[ref] = addr
        comps[addr] = (ref, props.get('LCSC', props.get('lcsc_id', '')))
        for c in node:
            if isinstance(c, list) and c and c[0] == 'pad':
                net = ''
                for p in c:
                    if isinstance(p, list) and p and p[0] == 'net':
                        net = p[-1]
                nets[net].add(addr + '.' + c[1])
for k in sorted(comps):
    print('COMP', k, comps[k][0], comps[k][1])
for n in sorted(nets):
    print('NET', repr(n), ' '.join(sorted(nets[n])))
