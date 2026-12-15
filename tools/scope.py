"""Afterglow — interactive history of the gain reported by Auto Snap."""
import math
import time
from collections import deque

from tools.meters import BANDS, SOURCES, Reader

BG, PANEL, GRID = '#08121f', '#101f32', '#233b52'
INK, DIM, UP, DOWN = '#eef6ff', '#9bb5cf', '#4be5bb', '#ff9f6a'
LEFT, TOP, ROWS = 64, 344, 100
RIGHT = LEFT + 10 * BANDS
MODES = ('Processado', 'Original', 'Delta', 'Transientes', 'Tonal', 'Anterior')


def band_label(i):
    # DSP uses floor(log1000(f / 20) * 87), clipping the outer edges.
    edge = lambda j: 20 * 1000 ** (j / (BANDS - 1))
    if i == 0:
        return f'< {edge(1):.1f} Hz'
    if i == BANDS - 1:
        return '≥ 20 kHz'
    return f'{edge(i):.1f}–{edge(i+1):.1f} Hz'


def color(gain):
    target = (75, 229, 187) if gain >= 0 else (255, 159, 106)
    amount = min(1, abs(gain) / 6) ** .65
    return bytes(round(a + (b-a)*amount) for a,b in zip((16,31,50), target))


PALETTE = [color(i/10) for i in range(-60,61)]


def stripe(frame):
    return b''.join(PALETTE[60 + round(max(-6,min(6,g))*10)] for g in frame.gain)


class Scope:
    def __init__(self, root):
        import tkinter as tk
        self.tk, self.root = tk, root
        root.title('Stack Overdrive   /   Afterglow')
        root.resizable(False, False)
        self.canvas = c = tk.Canvas(root, width=978, height=608, bg=BG, highlightthickness=0)
        c.pack()
        self.history = deque(maxlen=ROWS)
        self.readers = [Reader(name) for name in SOURCES]
        self.source = 0
        self.selected = None
        self.frozen = False
        self.pointer = None
        self.last = 0
        self.label(28, 29, 'AFTERGLOW', INK, 17, True)
        self.label(203, 30, 'STACK OVERDRIVE   /   88 BANDAS', DIM, 9, True)
        for x, width, name, command in [(560,180,'Fonte automática',self.switch),
                                        (756,188,'Congelar   [Espaço]',self.toggle)]:
            b = tk.Button(c, text=name, command=command, bg=GRID, fg=INK, bd=0,
                          activebackground=UP, activeforeground=BG, cursor='hand2',
                          font=('Segoe UI',-14,'bold'), takefocus=False)
            c.create_window(x, 13, anchor='nw', window=b, width=width, height=34)
            if x == 560:
                self.selector = b
            else:
                self.pause = b
        self.status = self.label(29,72,'Buscando sinal…',DIM)
        c.create_rectangle(LEFT,100,RIGHT,260,fill=PANEL,outline='')
        for j in (-1,0,1):
            y = 180 - 68*j
            self.label(19,y,('+9' if j>0 else '−9' if j<0 else 'dB'),DIM,9)
            c.create_line(LEFT,y,RIGHT,y,fill=GRID)
        self.bars = []
        for i in range(BANDS):
            x = LEFT+10*i+1
            self.bars.append((c.create_rectangle(x,260,x+8,260,fill='#294969',outline=''),
                              c.create_rectangle(x,180,x+8,181,fill=DIM,outline='')))
        for hz in (20,50,100,200,500,1000,2000,5000,10000,20000):
            x = LEFT+10*(BANDS-1)*math.log(hz/20,1000)
            self.label(x,277,str(hz) if hz<1000 else f'{hz//1000}k',DIM,9,anchor='center')
        self.label(LEFT,318,'HISTÓRICO DE GANHO',INK,10,True)
        self.label(288,318,'↑ reforço',UP,10,True)
        self.label(389,318,'↓ corte',DOWN,10,True)
        self.label(484,318,'Cor máxima em ±6 dB',DIM,9)
        self.label(RIGHT,318,'Mais recente no topo',DIM,9,anchor='e')
        self.image = c.create_image(LEFT,TOP,anchor='nw')
        self.footer = self.label(LEFT,575,'',INK,10)
        c.bind('<Motion>',self.hover)
        c.bind('<Leave>',lambda e:self.hover(None))
        c.bind('<Button-1>',lambda e:self.toggle())
        root.bind('<space>',lambda e:self.toggle())
        root.protocol('WM_DELETE_WINDOW',self.close)
        self.draw()
        self.tick()

    def label(self,x,y,text,fill,size=11,bold=False,anchor='w'):
        return self.canvas.create_text(x,y,text=text,fill=fill,anchor=anchor,
                                       font=('Segoe UI',-round(size*1.35),'bold' if bold else 'normal'))

    def close(self):
        for reader in self.readers:
            reader.close()
        self.root.destroy()

    def reset(self):
        self.history.clear()
        self.selected = None
        self.draw()

    def switch(self):
        for reader in self.readers:
            reader.close()
        self.source = (self.source+1) % (len(self.readers)+1)
        self.selector.configure(text=self.readers[self.source-1].name if self.source else 'Fonte automática')
        if self.frozen:
            self.toggle()
        self.reset()

    def toggle(self):
        if not self.history:
            return
        self.frozen = not self.frozen
        self.pause.configure(text='Retomar   [Espaço]' if self.frozen else 'Congelar   [Espaço]',
                             bg=UP if self.frozen else GRID,fg=BG if self.frozen else INK)
        if not self.frozen:
            self.reset()
        else:
            self.inspect()

    def tick(self):
        if not self.frozen:
            now = time.monotonic()
            candidates = [self.readers[self.source-1]] if self.source else self.readers
            for reader in candidates:
                f = reader.read()
                if f is None or (not self.source and max(f.levels)<=1e-7):
                    continue
                if reader.name != self.selected or (self.history and
                        (f.rate,f.mode) != (self.history[0][0].rate,self.history[0][0].mode)):
                    self.history.clear()
                    self.selected = reader.name
                if not self.history or self.history[0][0].stamp != f.stamp:
                    self.history.appendleft((f,stripe(f)))
                    self.last = now
                    self.draw()
                break
            if self.history and now-self.last > .8:
                self.reset()
        self.root.after(65 if self.history and not self.frozen else 230,self.tick)

    def draw(self):
        raw = b''.join(row for _,row in self.history)
        raw += color(0)*BANDS*(ROWS-len(self.history))
        bitmap = self.tk.PhotoImage(data=f'P6\n{BANDS} {ROWS}\n255\n'.encode()+raw,format='PPM')
        self.photo = bitmap.zoom(10,2)
        self.canvas.itemconfigure(self.image,image=self.photo)
        self.inspect()

    def hover(self,e):
        self.pointer = (e.x,e.y) if e and LEFT<=e.x<RIGHT and 100<=e.y<TOP+2*ROWS else None
        self.inspect()

    def inspect(self):
        c = self.canvas
        c.delete('cursor')
        row, index = 0, None
        if self.pointer and self.history:
            x,y = self.pointer
            index = (x-LEFT)//10
            if self.frozen and y>=TOP:
                row = min(len(self.history)-1,(y-TOP)//2)
                c.create_line(LEFT,TOP+2*row,RIGHT,TOP+2*row,fill=INK,tags='cursor')
            x = LEFT+10*index+5
            for a,b in [(100,260),(TOP,TOP+2*ROWS)]:
                c.create_line(x,a,x,b,fill=INK,dash=(2,4),tags='cursor')
        f = self.history[row][0] if self.history else None
        for i,(level,gain) in enumerate(self.bars):
            x = LEFT+i*10+1
            amp = max(0,min(1,1+20*math.log10(max(f.levels[i],1e-6))/84)) if f else 0
            g = f.gain[i] if f else 0
            c.coords(level,x,260-150*amp,x+8,260)
            c.coords(gain,x,180,x+8,180-max(-9,min(9,g))*7.55)
            c.itemconfigure(gain,fill=UP if g>0 else DOWN)
        status = 'Aguardando o Auto Snap   /   Confira a fonte e a saída ativa no APO'
        hint = 'Passe o mouse sobre uma banda. Congele para explorar o histórico com o cursor.'
        if f:
            state = 'PAUSA' if self.frozen else 'AO VIVO'
            status = (f'{state}    /    {self.selected}    ·    {f.rate} Hz    ·    {MODES[f.mode]}'
                      f'        Pico de ganho  {max(0,max(f.gain)):+.1f} dB        Corte  {min(0,min(f.gain)):.1f} dB'
                      f'        Limitador  {abs(f.reduction):.1f} dB')
            if index is not None:
                age = ((self.history[0][0].stamp-f.stamp)&0xffffffff)/1000
                value = f'{f.gain[index]:+.2f} dB' if f.levels[index]>0 else 'sem leitura'
                hint = f'{band_label(index)}     /     Ganho   {value}     ·     {age:.2f} s antes do último quadro'
        c.itemconfigure(self.status,text=status,fill=UP if f and not self.frozen else INK)
        c.itemconfigure(self.footer,text=hint)


def run():
    import tkinter as tk
    root = tk.Tk()
    Scope(root)
    root.mainloop()

