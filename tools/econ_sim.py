#!/usr/bin/env python3
"""Daylight Not Included: economy and pacing simulator (PROGRESSION).

Plays a sensible, slightly slow human for 26 simulated minutes and reports when each pacing moment lands, then checks it against the
table in docs/BETA2_DESIGN.md section 7. It READS the real game data, so there is one truth:
  prices, sell prices, unlocks   Source/DNI/Core/DNIGame.cpp      (the item table)
  upgrade tiers                  Source/DNI/Story/DNIUpgrades.cpp (lines marked "// tier")
  orders and rep rewards         Content/Story/story.json
  reputation thresholds          Source/DNI/Story/DNIStoryData.h
Crop timings are CROPS' numbers (docs/design/CROPS.md); the light model constants are below and in docs/ECONOMY.md.

  python tools/econ_sim.py                run, print the timeline, exit 1 if pacing is off
  python tools/econ_sim.py --check        only validate the data files (ids exist, prices sane)
  python tools/econ_sim.py --runs 20 -q   average 20 jittered players, short output
  python tools/econ_sim.py --csv out.csv  also write money/beds per second
"""
import json, re, sys, random, os, argparse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = ROOT


# ------------------------------------------------------------------------------------------------------------ data
def load_items():
    src = open(os.path.join(SRC, 'Source/DNI/Core/DNIGame.cpp'), encoding='utf-8').read()
    pat = re.compile(r'^\s*\{ (\w+), LOCTEXT\("\w+", "([^"]*)"\), LOCTEXT\("\w+", "([^"]*)"\), K::(\w+), (\d+), (\d+), (\d+)(?:, ([\w:]+))?', re.M)
    items = {}
    for m in pat.finditer(src):
        i, name, blurb, kind, price, sell, stack, req = m.groups()
        req = (req or 'None').replace('DNIMilestones::', '')
        req = 'None' if req == 'NAME_None' else req
        items[i] = dict(id=i, name=name, kind=kind, price=int(price), sell=int(sell), stack=int(stack), req=req)
    return items


def load_upgrades():
    src = open(os.path.join(SRC, 'Source/DNI/Story/DNIUpgrades.cpp'), encoding='utf-8').read()
    ups, cur = {}, None
    for line in src.splitlines():
        m = re.search(r'\{ DNIUpgradeIds::(\w+),', line)
        if m:
            cur = m.group(1)
            ups[cur] = []
        m = re.search(r'LOCTEXT\("\w+", "([^"]*)"\), LOCTEXT\("\w+", "[^"]*"\), (\d+), (\d), ([\d.]+)f \}.*// tier', line)
        if m and cur:
            ups[cur].append(dict(name=m.group(1), price=int(m.group(2)), level=int(m.group(3)), value=float(m.group(4))))
    return ups


def load_story():
    story = json.load(open(os.path.join(ROOT, 'Content/Story/story.json'), encoding='utf-8'))
    for o in story['orders']:       # plain orders have one line; "items" orders several
        o['lines'] = [(i['item'], i['count']) for i in o['items']] if 'items' in o else [(o['item'], o['count'])]
        o['total'] = sum(c for _, c in o['lines'])
    return story


def load_thresholds():
    h = open(os.path.join(SRC, 'Source/DNI/Story/DNIStoryData.h'), encoding='utf-8').read()
    m = re.search(r'Thresholds\[MaxLevel\] = \{([^}]*)\}', h)
    return [int(x) for x in m.group(1).split(',')]


# Crop timings, seconds at full light and water (CROPS, 15 Dec). need: how many "bed lights" one plant uses.
CROPS = {
    'Tomato':     dict(ripen=25,  regrow=20, fruits=3, single=False, need=1.0),   # Beta 3 (FLOW): ripe in ~25 s of good light
    'Carrot':     dict(ripen=35,  regrow=0,  fruits=1, single=True,  need=1.0, seedback=0.25),
    'Strawberry': dict(ripen=50,  regrow=20, fruits=5, single=False, need=0.35),
    'Chili':      dict(ripen=70,  regrow=35, fruits=3, single=False, need=1.3),
    'Pumpkin':    dict(ripen=180, regrow=0,  fruits=1, single=True,  need=1.0),
    'Glowcap':    dict(ripen=80,  regrow=40, fruits=2, single=False, need=0.0),   # lives in the dark
    'Mushroom':   dict(ripen=45,  regrow=25, fruits=2, single=False, need=0.2),   # CROPS real numbers, 15 Dec
    'Potato':     dict(ripen=90,  regrow=0,  fruits=1, single=True,  need=1.0, seedback=0.3),
    'Glowberry':  dict(ripen=65,  regrow=30, fruits=3, single=False, need=0.7),
    'Sunflower':  dict(ripen=120, regrow=60, fruits=1, single=False, need=1.7),   # needs Full 0.12 vs tomato 0.07
}

# Light model: one full beam (1.0) feeds K beds at full speed. One beam output serves REACH_BEAM beds; a diffuser serves 16.
K = 12.0
REACH_BEAM = 5
REACH_DIFFUSER = 16
BASE_ATTEN = 0.06       # beam loss over the cave at clarity 1.0
SPLIT_KEEP, PRISM_KEEP = 0.93, 0.92
GEN_BEAM = 0.15         # beam power one generator drinks
HARVESTER_BEDS = 8
DRY_AFTER = 360         # seconds a watered bed stays wet

# Player model: seconds each action takes (a thoughtful person, not a speed-runner)
T = dict(pick_per_bed=3.0, sell_trip=22.0, lift_trip=30.0, place=6.0, water_per_bed=3.0, spring_trip=16.0, plant=3.0, aim=30.0)

# Pacing targets (design section 7): (seconds, tolerance)
TARGETS = {
    'first_lit':         (90, 30),
    'first_sale':        (180, 40),
    'mirror_aimed':      (300, 60),
    'splitter_6beds':    (480, 90),
    'belts_to_chute':    (660, 90),
    'auto_loop':         (840, 110),
    'diffuser_or_prism': (1020, 120),
    'first_upgrade':     (1200, 90),
}


# ------------------------------------------------------------------------------------------------------------ the sim
class Sim:
    def __init__(self, seed, items, ups, story, thresholds, horizon=1560):
        self.rng = random.Random(seed)
        self.items, self.ups, self.story, self.th, self.horizon = items, ups, story, thresholds, horizon
        self.t = 0
        self.money = 30
        self.earned = 0
        self.spent = 0
        self.rep = 0
        self.rep_level = 1
        self.milestones = {'TutorialDone'}
        self.events = {}
        self.beds = []
        self.carry = {}
        self.built = dict(Mirror=0, Splitter=0, Prism=0, Diffuser=0, Scaffold=0, Belt=0, Pylon=0, Generator=0, Harvester=0, Sprinkler=0)
        self.tier = {k: 0 for k in ups}
        self.busy = 0
        self.away = False
        self.then = None
        self.sold_total = {}
        self.order_fill = {}
        self.opened = {}
        self.orders_done = set()
        self.log = []
        self.phase = 0
        self.paid = set()
        self.goal_rep = {g['id']: g.get('rep', 0) for g in story['goals']}
        self.series = []

    # ---- data helpers
    def price(self, i): return self.items[i]['price']

    def unlocked(self, i):
        r = self.items[i]['req']
        return r == 'None' or r in self.milestones

    def mark(self, name):
        self.events.setdefault(name, self.t)

    def note(self, msg): self.log.append((self.t, msg))

    def goal(self, gid):
        """Pay a goal's reputation once (story.json goals carry "rep")."""
        if gid in self.paid:
            return
        self.paid.add(gid)
        r = self.goal_rep.get(gid, 0)
        if r:
            self.add_rep(r)
            self.note('Goal %s (+%d rep)' % (gid, r))

    def pay(self, amount):
        assert self.money >= amount, (amount, self.money)
        self.money -= amount
        self.spent += amount

    def gain(self, amount):
        self.money += amount
        self.earned += amount

    def add_rep(self, n):
        self.rep += n
        lvl = 1 + sum(1 for x in self.th[1:] if self.rep >= x)
        while self.rep_level < lvl:
            self.rep_level += 1
            self.milestones.add('Rep%d' % self.rep_level)
            self.note('Reputation level %d' % self.rep_level)

    # ---- light
    def mirror_reflect(self):
        t = self.tier['MirrorTier']
        return 0.80 if t == 0 else self.ups['MirrorTier'][t - 1]['value']

    def clarity(self):
        t = self.tier['BeamClarity']
        return 1.0 if t == 0 else self.ups['BeamClarity'][t - 1]['value']

    def beam_power(self):
        p = self.mirror_reflect() * (1 - BASE_ATTEN * self.clarity())
        p *= SPLIT_KEEP ** self.built['Splitter'] * PRISM_KEEP ** self.built['Prism']
        if self.built['Generator']:
            p -= GEN_BEAM
        return max(0.0, p)

    def reach(self):
        if self.built['Mirror'] == 0:
            return 3
        beams = 1 + self.built['Splitter'] + 3 * self.built['Prism']
        beams -= 1 if self.built['Generator'] else 0
        beams -= self.built['Diffuser']
        return max(0, beams) * REACH_BEAM + self.built['Diffuser'] * REACH_DIFFUSER

    def light_rate(self):
        """Growth speed 0..1 shared by every lit bed that needs light."""
        if self.built['Mirror'] == 0:
            return 0.0 if self.away else 1.0          # the hand mirror works while you stand in the Sunspot
        lit = [b for b in self.beds if CROPS[b['crop']]['need'] > 0][: self.reach()]
        need = sum(CROPS[b['crop']]['need'] for b in lit)
        return 1.0 if need <= 0 else min(1.0, K * self.beam_power() / need)

    # ---- beds
    def bed_limit(self):
        return 3 if self.built["Mirror"] == 0 else self.reach()

    def count(self, crop): return sum(1 for b in self.beds if b['crop'] == crop)

    def remaining(self, o):
        return {item: count - self.order_fill.get((o['id'], item), 0) for item, count in o['lines'] if count - self.order_fill.get((o['id'], item), 0) > 0}

    def choose_crop(self):
        for o in self.open_orders():
            for c, left in self.remaining(o).items():
                if c != 'Tomato' and self.unlocked(c + 'Seed') and self.count(c) < 3 and self.count(c) * CROPS[c]['fruits'] < left:
                    return c
        n = len(self.beds)
        for c, div in (('Sunflower', 10), ('Glowberry', 8), ('Glowcap', 8), ('Pumpkin', 8), ('Chili', 5), ('Strawberry', 5)):
            if self.unlocked(c + 'Seed') and self.count(c) < max(1, n // div):
                return c
        return 'Tomato'

    def new_bed(self, crop):
        return dict(crop=crop, state='grow', prog=0.0, target=CROPS[crop]['ripen'], fruits=0, wet=DRY_AFTER, ripe_for=0)

    # ---- orders
    def cond(self, text):
        if not text:
            return True
        k, _, v = text.partition(':')
        if k == 'milestone':
            return v in self.milestones
        if k == 'order':
            return v in self.orders_done
        return True

    def open_orders(self):
        out = []
        for o in self.story['orders']:
            if o.get('daily'):
                continue   # the rotating daily board is ignored: the sim only models the story orders (conservative)
            if len(out) >= 3:
                break
            if o['id'] not in self.orders_done and self.cond(o.get('when', '')):
                out.append(o)
                self.opened.setdefault(o['id'], self.t)
        return out

    def spread_sales(self, crop, n):
        for o in self.open_orders():
            for item, count in o['lines']:
                if item == crop and n > 0:
                    key = (o['id'], item)
                    take = min(n, count - self.order_fill.get(key, 0))
                    self.order_fill[key] = self.order_fill.get(key, 0) + take
                    n -= take
            if not self.remaining(o):
                self.orders_done.add(o['id'])
                bonus = o.get('rushBonus', 0) if o.get('rush') and self.t - self.opened.get(o['id'], self.t) <= o['rush'] else 0
                self.gain(o['money'] + bonus)
                self.add_rep(o.get('rep', 0))
                self.note('Order done: %s (+%d coins%s, +%d rep)' % (o['id'], o['money'], ' +%d rush' % bonus if bonus else '', o.get('rep', 0)))
                self.mark('first_order')

    def sell(self, crop, n):
        if n <= 0:
            return
        self.gain(self.items[crop]['sell'] * n)
        self.sold_total[crop] = self.sold_total.get(crop, 0) + n
        if 'FirstSale' not in self.milestones:
            self.milestones.add('FirstSale')
            self.mark('first_sale')
        self.spread_sales(crop, n)

    # ---- machines
    def automated(self):
        return self.built['Harvester'] > 0 and self.built['Generator'] > 0 and self.built['Belt'] >= 12

    def sprinklers_cover(self):
        return self.built['Sprinkler'] * 8 >= len(self.beds) and self.built['Generator'] > 0

    def grow(self):
        rate = self.light_rate()
        auto_beds = HARVESTER_BEDS * self.built['Harvester'] if self.automated() else 0
        speed = [1.0, 1.25, 1.5, 1.75][self.tier['HarvesterSpeed']]
        for idx, b in enumerate(self.beds):
            c = CROPS[b['crop']]
            if self.sprinklers_cover():
                b['wet'] = DRY_AFTER
            b['wet'] -= 1
            if b['state'] == 'grow':
                lit = c['need'] == 0 or idx < self.reach()
                if lit and b['wet'] > 0:
                    b['prog'] += 1.0 if c['need'] == 0 else rate
                    if b['prog'] >= b['target']:
                        b['state'] = 'ripe'
                        b['fruits'] = c['fruits']
                        b['ripe_for'] = 0
            elif b['state'] == 'ripe':
                b['ripe_for'] += 1
                if idx < auto_beds and b['ripe_for'] >= 6 / speed:
                    n, b['fruits'] = b['fruits'], 0
                    self.mark('auto_loop')
                    self.sell(b['crop'], n)
                    self.after_pick(b)

    def after_pick(self, b):
        c = CROPS[b['crop']]
        if c['single']:
            nxt = self.choose_crop()
            cost = self.price(nxt + 'Seed')
            if nxt == b['crop'] and self.rng.random() < c.get('seedback', 0):
                cost = 0
            if self.money >= cost:
                self.pay(cost)
                b.update(self.new_bed(nxt))
            else:
                b['state'] = 'empty'
        else:
            b.update(state='grow', prog=0.0, target=c['regrow'])

    # ---- player
    def start(self, secs, away, then=None):
        self.busy = max(1, int(round(secs * self.rng.uniform(0.9, 1.15))))
        self.away = away
        self.then = then

    def next_tier(self, uid):
        t = self.tier[uid]
        return self.ups[uid][t] if t < len(self.ups[uid]) else None

    def build(self, what, n=1):
        self.built[what] += n
        if what == 'Mirror':
            self.milestones.update(['MirrorPlaced', 'FirstAim'])
            self.mark('mirror_aimed')
            self.goal('t12_auto')
        if what == 'Splitter': self.goal('g_splitter')
        if what == 'Generator': self.goal('g_generator')
        if what == 'Belt':
            self.mark('belts_to_chute')
            self.goal('g_belt')
        if what in ('Diffuser', 'Prism'):
            self.mark('diffuser_or_prism')
            self.goal('g_diffuser' if what == 'Diffuser' else 'g_prism')
        self.note('Built %s x%d' % (what, n))

    def buy_up(self, uid):
        nt = self.next_tier(uid)
        self.tier[uid] += 1
        self.mark('first_upgrade' if uid == 'MirrorTier' else 'other_upgrade')
        self.goal('g_upgrade')
        self.note('Upgrade: ' + nt['name'])

    def wants(self):
        """The shopping list in the order a sensible player wants things. (key, cost, available, seconds at the farm, apply, lift trip)"""
        P, W = self.price, []
        up = self.next_tier

        def add(key, cost, ok, place, apply, trip=True):
            W.append((key, cost, ok, place, apply, trip))

        mirror = self.built['Mirror'] > 0
        add('mirror', P('MirrorMount'), 'FirstSale' in self.milestones and not mirror, T['place'] + T['aim'], lambda: self.build('Mirror'))
        if mirror:
            add('splitter', P('Splitter'), self.unlocked('Splitter') and self.built['Splitter'] == 0, T['place'] + 20, lambda: self.build('Splitter'))
            add('can1', self.ups['CanSize'][0]['price'], self.tier['CanSize'] == 0 and self.rep_level >= 2 and len(self.beds) >= 6, 0, lambda: self.buy_up('CanSize'), False)
            add('belts', 12 * P('Conveyor'), self.unlocked('Conveyor') and self.built['Belt'] == 0 and len(self.beds) >= 6, 40, lambda: self.build('Belt', 12))
            add('pylon', 2 * P('PowerPylon'), self.unlocked('PowerPylon') and self.built['Pylon'] == 0 and self.built['Belt'] > 0, 14, lambda: self.build('Pylon', 2))
            add('generator', P('SolarGenerator'), self.unlocked('SolarGenerator') and self.built['Generator'] == 0 and self.built['Belt'] > 0, T['place'] + 25, lambda: self.build('Generator'))
            add('harvester1', P('Harvester'), self.unlocked('Harvester') and self.built['Harvester'] == 0 and self.built['Generator'] > 0, T['place'] + 12, lambda: self.build('Harvester'))
            add('scaffold+diffuser', 3 * P('Scaffold') + P('Diffuser'), self.unlocked('Diffuser') and self.built['Diffuser'] == 0 and self.built['Harvester'] > 0, 40, lambda: (self.build('Scaffold', 3), self.build('Diffuser')))
            u = up('MirrorTier')
            add('mirror up', u['price'] if u else 0, bool(u) and self.rep_level >= u['level'] and self.built['Diffuser'] > 0, 0, lambda: self.buy_up('MirrorTier'), False)
            add('prism', P('Prism'), self.unlocked('Prism') and self.built['Prism'] == 0 and self.built['Diffuser'] > 0, T['place'] + 25, lambda: self.build('Prism'))
            add('harvester2', P('Harvester'), self.unlocked('Harvester') and self.built['Harvester'] == 1 and len(self.beds) > 8, T['place'] + 10, lambda: self.build('Harvester'))
            add('sprinkler', P('Sprinkler'), self.unlocked('Sprinkler') and self.built['Sprinkler'] * 8 < len(self.beds) and self.built['Generator'] > 0, T['place'] + 8, lambda: self.build('Sprinkler'))
            for uid in ('MirrorTier', 'HarvesterSpeed', 'GeneratorEfficiency', 'BeamClarity', 'CanSize'):
                nt = up(uid)
                if nt and self.built['Prism'] > 0:
                    add('up ' + uid, nt['price'], self.rep_level >= nt['level'], 0, (lambda u=uid: self.buy_up(u)), False)
        return W

    def next_cost(self):
        for key, cost, ok, place, apply, trip in self.wants():
            if ok:
                return cost
        return 0

    def pick_batch(self, ripe):
        n = min(len(ripe), 8)

        def done(batch=ripe[:n]):
            for b in batch:
                if b['state'] == 'ripe':
                    self.carry[b['crop']] = self.carry.get(b['crop'], 0) + b['fruits']
                    b['fruits'] = 0
                    self.after_pick(b)
        self.start(T['pick_per_bed'] * n, False, done)

    def decide(self):
        if len(self.beds) < min(self.bed_limit(), 6 if self.built['Mirror'] else 3) or (len(self.beds) < self.bed_limit() and self.money >= 120):
            crop = self.choose_crop()
            cost = self.price('CropBed') + self.price(crop + 'Seed')
            if self.money >= cost:
                def done(cost=cost, crop=crop):
                    self.pay(cost)
                    self.beds.append(self.new_bed(crop))
                return self.start(T['place'] + T['plant'] + 2, False, done)
        for key, cost, ok, place, apply, trip in self.wants():
            if not ok:
                continue
            if self.money >= cost:
                def done(cost=cost, apply=apply):
                    self.pay(cost)
                    apply()
                return self.start((T['lift_trip'] if trip else 6) + place, True, done)
            break      # save up for the first thing on the list
        carried = sum(self.carry.values())
        if carried >= 18 or (carried >= 5 and self.money < self.next_cost() and self.rng.random() < 0.5):
            def done():
                for c, n in list(self.carry.items()):
                    self.sell(c, n)
                self.carry.clear()
            return self.start(T['sell_trip'], True, done)
        auto_n = HARVESTER_BEDS * self.built['Harvester'] if self.automated() else 0
        ripe = [b for i, b in enumerate(self.beds) if b['state'] == 'ripe' and i >= auto_n]
        if ripe:
            return self.pick_batch(ripe)
        for b in self.beds:
            if b['state'] == 'empty':
                crop = self.choose_crop()
                cost = self.price(crop + 'Seed')
                if self.money >= cost:
                    def done(b=b, crop=crop, cost=cost):
                        self.pay(cost)
                        b.update(self.new_bed(crop))
                    return self.start(T['plant'], False, done)
        if not self.sprinklers_cover():
            thirsty = [b for b in self.beds if b['wet'] < 50 and b['state'] != 'empty']
            if thirsty:
                batch = thirsty[:[6, 9, 14, 20][self.tier['CanSize']]]

                def done(batch=batch):
                    for b in batch:
                        b['wet'] = DRY_AFTER
                return self.start(T['spring_trip'] + T['water_per_bed'] * len(batch), True, done)
        # an open order wants a crop we are not growing: turn one tomato bed over to it
        for o in self.open_orders():
            for c, left in self.remaining(o).items():
                if c != 'Tomato' and self.unlocked(c + 'Seed') and self.count(c) == 0 and self.money >= self.price(c + 'Seed'):
                    spare = [b for b in self.beds if b['crop'] == 'Tomato' and b['state'] == 'grow']
                    if len(self.beds) >= 4 and spare:
                        def done(b=min(spare, key=lambda x: x['prog']), c=c):
                            if self.money >= self.price(c + 'Seed'):
                                self.pay(self.price(c + 'Seed'))
                                b.update(self.new_bed(c))
                        return self.start(T['plant'] + 4, False, done)
        if len(self.beds) < self.bed_limit():
            crop = self.choose_crop()
            cost = self.price('CropBed') + self.price(crop + 'Seed')
            if self.money >= cost + 5:
                def done(cost=cost, crop=crop):
                    self.pay(cost)
                    self.beds.append(self.new_bed(crop))
                return self.start(T['place'] + T['plant'] + 2, False, done)
        carried = sum(self.carry.values())
        if carried >= 6 or (carried > 0 and self.money < self.next_cost()) or (carried > 0 and self.rng.random() < 0.2):
            def done():
                for c, n in list(self.carry.items()):
                    self.sell(c, n)
                self.carry.clear()
            return self.start(T['sell_trip'], True, done)
        self.away = False      # stand in the Sunspot with the hand mirror

    def tutorial(self):
        """The scripted first minutes with a human's reading pauses: beds, seeds, water, hand mirror."""
        def beds():
            self.pay(3 * self.price('CropBed'))
            self.beds = [dict(self.new_bed('Tomato'), state='dry') for _ in range(3)]

        def plant():
            for b in self.beds:
                b['state'] = 'seedless'

        def water():
            for b in self.beds:
                b.update(state='grow', wet=DRY_AFTER)

        def light():
            self.mark('first_lit')
        steps = [(34, False, beds), (10, False, plant), (T['spring_trip'] + 20, True, water), (10, False, light)]
        if self.phase < len(steps):
            secs, away, fn = steps[self.phase]
            self.start(secs, away, fn)
            self.phase += 1
            return True
        return False

    def run(self):
        for self.t in range(1, self.horizon + 1):
            self.grow()
            if self.built['Splitter'] and len(self.beds) >= 6:
                self.mark('splitter_6beds')
            if len(self.beds) >= 6: self.goal('g_beds')
            if self.built['Harvester'] and self.automated() and 'auto_loop' in self.events: self.goal('g_harvester')
            if any(b['crop'] != 'Tomato' for b in self.beds): self.goal('g_crop')
            if self.orders_done: self.goal('g_orders')
            if self.busy > 0:
                self.busy -= 1
                if self.busy == 0 and self.then:
                    f, self.then = self.then, None
                    f()
            elif self.phase < 4 or not self.events.get('first_lit'):
                self.tutorial()
            else:
                self.decide()
            self.series.append((self.t, self.money, len(self.beds), self.rep))
        return self


# ------------------------------------------------------------------------------------------------------------ reporting
def fmt(t): return '%d:%02d' % (t // 60, t % 60)


def check_data(items, ups, story, th):
    bad = []
    for o in story['orders']:
        for item, _ in o['lines']:
            if item not in items:
                bad.append('order %s wants unknown item %s' % (o['id'], item))
        if o.get('gift') and o['gift'] not in items:
            bad.append('order %s gift %s unknown' % (o['id'], o['gift']))
    for i in items.values():
        if i['kind'] in ('Buildable', 'Seed') and i['price'] <= 0:
            bad.append('%s has no price' % i['id'])
        if i['kind'] == 'Produce' and i['sell'] <= 0:
            bad.append('%s has no sell price' % i['id'])
        if i['req'] != 'None' and not re.match(r'^(Rep[2-5]|FirstSale|FirstAim|FertiliserUnlocked)$', i['req']):
            bad.append('%s requires unknown milestone %s' % (i['id'], i['req']))
    for c in CROPS:
        if c not in items or c + 'Seed' not in items:
            bad.append('crop %s has no item or seed' % c)
    for u in ups:
        prices = [t['price'] for t in ups[u]]
        if not prices or prices != sorted(prices):
            bad.append('upgrade %s tiers missing or get cheaper' % u)
    for kind in ('orders', 'notes', 'goals', 'achievements'):
        ids = [x['id'] for x in story.get(kind, [])]
        for i in set(ids):
            if ids.count(i) > 1:
                bad.append('duplicate %s id %s' % (kind, i))
    order_ids = {o['id'] for o in story['orders']}
    for kind in ('orders', 'notes', 'goals'):
        for x in story[kind]:
            for field in ('when', 'done', 'until', 'skip'):
                v = x.get(field, '')
                if v.startswith('order:') and v[6:] not in order_ids:
                    bad.append('%s %s: %s names a missing order' % (kind, x['id'], field))
    people = {p['id'] for p in story['people']}
    for kind in ('orders', 'notes'):
        for x in story[kind]:
            if x['from'] not in people:
                bad.append('%s %s: unknown person %s' % (kind, x['id'], x['from']))
    total_rep = sum(o.get('rep', 0) for o in story['orders']) + sum(g.get('rep', 0) for g in story['goals']) + sum(a.get('rep', 0) for a in story['achievements'])
    if total_rep < th[-1] + 40:
        bad.append('only %d reputation exists in total; level 5 needs %d (leave room to spare)' % (total_rep, th[-1]))
    if len(th) != 5:
        bad.append('reputation thresholds: %s' % th)
    for c, d in CROPS.items():
        if c in items and c + 'Seed' in items and items[c]['sell'] * d['fruits'] <= items[c + 'Seed']['price']:
            bad.append('%s loses money per planting' % c)
    return bad


def crop_table(items):
    print('\nCrop value (coins per bed-minute at full light, picked within 8 s):')
    for c, d in CROPS.items():
        cycle = (d['ripen'] if d['single'] else d['regrow']) + 8
        per = items[c]['sell'] * d['fruits']
        seed = items[c + 'Seed']['price'] if d['single'] else 0
        per_light = ((per - seed) / cycle * 60) / d['need'] if d['need'] else float('inf')
        print('  %-11s sells %3d x%d = %3d  seed %2d  -> %5.1f/min  needs %.2f light (%5.1f/min per light)  opens at %s'
              % (c, items[c]['sell'], d['fruits'], per, items[c + 'Seed']['price'], (per - seed) / cycle * 60, d['need'], per_light, items[c + 'Seed']['req']))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', help='project root to read Source/ from (a worktree); story.json always comes from the main folder')
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--csv')
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--runs', type=int, default=1)
    ap.add_argument('-q', action='store_true')
    a = ap.parse_args()
    global SRC
    SRC = a.src or ROOT
    items, ups, story, th = load_items(), load_upgrades(), load_story(), load_thresholds()
    bad = check_data(items, ups, story, th)
    print('Items: %d  Upgrade ladders: %d  Orders: %d  Rep thresholds: %s' % (len(items), len(ups), len(story['orders']), th))
    for b in bad:
        print('DATA PROBLEM:', b)
    if a.check:
        crop_table(items)
        sys.exit(1 if bad else 0)
    results = [Sim(a.seed + i, items, ups, story, th).run() for i in range(a.runs)]
    r = results[0]
    if not a.q:
        crop_table(items)
    print('\nPacing (seed %d%s):' % (a.seed, '' if a.runs == 1 else ', mean of %d players' % a.runs))
    ok = not bad
    for key, (want, tol) in TARGETS.items():
        got = [x.events.get(key) for x in results]
        known = [g for g in got if g is not None]
        avg = sum(known) / len(known) if len(known) == len(results) else None
        status = 'MISSED' if avg is None else ('ok' if abs(avg - want) <= tol else ('EARLY' if avg < want else 'LATE'))
        ok &= status == 'ok'
        print('  %-18s target %5s +-%2ds   got %6s   %s' % (key, fmt(want), tol, fmt(int(avg)) if avg is not None else '-', status))
    if not a.q:
        print('\nTimeline:')
        for t, m in r.log:
            print('  %5s  %s' % (fmt(t), m))
        print('\nEvery minute (money / beds / rep):')
        print('  ' + '  '.join('%s:%d/%d/%d' % (fmt(t), m, b, rp) for t, m, b, rp in r.series if t % 60 == 0))
        print('Earned %d, spent %d, orders done %d, sold %s' % (r.earned, r.spent, len(r.orders_done), r.sold_total))
        cash = [m for t, m, b, rp in r.series if t > 120]
        print('Average cash on hand %.0f (low is good: every coin is spoken for), most ever %d' % (sum(cash) / len(cash), max(cash)))
    if a.csv:
        with open(a.csv, 'w') as f:
            f.write('t,money,beds,rep\n')
            for row in r.series:
                f.write('%d,%d,%d,%d\n' % row)
    print('\nPACING OK' if ok else '\nPACING OFF')
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
