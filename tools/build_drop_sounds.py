"""Generate original embedded alert cues. Copyright (c) 2026 MadMike. MIT."""
from pathlib import Path
import math, struct, wave

ROOT = Path(__file__).resolve().parents[1] / 'resources/source/sounds'
RATE = 44100
CUES = {
    'soft-click': [(0, .09, 880), (0, .07, 1320)],
    'chime': [(0, .38, 1046.5), (.08, .35, 1568)],
    'bell': [(0, .65, 784), (0, .55, 1568), (0, .24, 2352)],
    'double-chime': [(0, .28, 987.77), (.22, .45, 1318.51)],
    'crystal': [(0, .32, 1318.51), (.1, .32, 1760), (.2, .4, 2093)],
    'fanfare': [(0, .2, 523.25), (.14, .2, 659.25), (.28, .2, 783.99), (.42, .5, 1046.5)],
}

# More prominent original cues: richer harmonics and sustained envelopes,
# with a -3.9 dBFS peak ceiling (the original subtle cues stay unchanged).
ATTENTION_CUES = {'alert-burst': 1.0, 'arcade-jackpot': 1.22,
                  'heavy-gong': 1.85, 'rising-siren': 1.12}

def envelope(age, duration, decay=0):
    if not 0 <= age < duration:
        return 0
    return min(1, age/.008)*min(1, (duration-age)/.025)*math.exp(-decay*age/duration)

def bright_tone(freq, age):
    phase=2*math.pi*freq*age
    return math.sin(phase)+.28*math.sin(phase*2)+.14*math.sin(phase*3)

def attention_sample(name,t):
    if name == 'alert-burst':
        return sum(bright_tone(1046.5 if i%2==0 else 783.99,t-i*.24)
                   *envelope(t-i*.24,.18,.3) for i in range(4))
    if name == 'arcade-jackpot':
        notes=[(0,.24,659.25),(.11,.24,783.99),(.22,.24,1046.5),(.33,.24,1318.51),
               (.48,.69,1046.5),(.48,.69,1318.51),(.48,.69,1568)]
        return sum(bright_tone(freq,t-start)*envelope(t-start,duration,1.8)
                   for start,duration,freq in notes)
    if name == 'heavy-gong':
        return sum(weight*math.sin(2*math.pi*164.81*ratio*t)*envelope(t,1.8,decay)
                   for ratio,weight,decay in [(1,1,1.8),(1.48,.65,2.8),(2.13,.38,4),(3.8,.2,7)])
    if name == 'rising-siren':
        result=0
        for start,duration,low,high in [(0,.46,550,1400),(.52,.54,700,1700)]:
            age=t-start
            if 0 <= age < duration:
                phase=2*math.pi*(low*age+(high-low)*age*age/(2*duration))
                result+=(math.sin(phase)+.22*math.sin(phase*3))*envelope(age,duration,.2)
        return result
    raise ValueError(name)
def build():
    ROOT.mkdir(parents=True, exist_ok=True)
    for name, notes in CUES.items():
        samples = []
        for i in range(math.ceil((max(t+d for t,d,f in notes)+.03)*RATE)):
            t=i/RATE
            sample=0
            for start,duration,freq in notes:
                age=t-start
                if 0 <= age < duration:
                    envelope=min(1, age/.008)*math.exp(-5*age/duration)*min(1,(duration-age)/.02)
                    sample += math.sin(2*math.pi*freq*age)*envelope
            samples.append(sample)
        peak=max(abs(s) for s in samples)
        pcm=b''.join(struct.pack('<h',round(s/peak*10000)) for s in samples)
        with wave.open(str(ROOT/(name+'.wav')), 'wb') as out:
            out.setparams((1,2,RATE,0,'NONE','not compressed'));out.writeframes(pcm)
    for name,duration in ATTENTION_CUES.items():
        samples=[attention_sample(name,i/RATE) for i in range(math.ceil(duration*RATE))]
        peak=max(abs(s) for s in samples)
        pcm=b''.join(struct.pack('<h',round(s/peak*21000)) for s in samples)
        with wave.open(str(ROOT/(name+'.wav')), 'wb') as out:
            out.setparams((1,2,RATE,0,'NONE','not compressed'));out.writeframes(pcm)
if __name__ == '__main__': build()
