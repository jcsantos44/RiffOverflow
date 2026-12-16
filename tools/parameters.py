# Parameter name, label, display range, unit, brief explanation.
PAGES = {
    'Ataque': [
        ('Impact','Impacto',0,9,'dB','Peso inicial do bumbo'),
        ('Snap','Estalo',0,9,'dB','Clique da caixa e dos pratos'),
        ('Tight','Cauda',0,15,'dB','Encurta o som após o golpe'),
        ('Texture','Palhetada',0,6,'dB','Detalhes curtos das cordas'),
        ('Sense','Sensibilidade',0,100,'%','Detecta golpes mais fracos'),
        ('Protect','Proteção vocal',0,100,'%','Preserva notas estáveis'),
        ('Split','Separação',0,100,'%','Exige sinais mais claros de percussão'),
        ('Sharp','Foco',0,100,'%','Poupa frequências vizinhas'),
        ('Ring','Ressonâncias',0,6,'dB','Reduz picos estreitos persistentes'),
        ('Floor','Piso',-90,-35,'dB','Ignora eventos abaixo do limiar')],
    'Instrumentos': [
        ('SubHit','Subgrave',0,5,'dB','Início do bumbo entre 30 e 95 Hz'),
        ('Rumble','Profundidade',0,3,'dB','Subgrave logo após o impacto'),
        ('BassDef','Baixo',0,4,'dB','Definição das notas graves'),
        ('Guitar','Guitarra',0,5,'dB','Reduz a aspereza entre 2 e 6 kHz'),
        ('Voice','Voz',0,2.5,'dB','Realça notas no centro estéreo'),
        ('Cymbal','Pratos',0,4,'dB','Brilho amplo com recuo em sons de S'),
        ('Even','Cor da caixa',0,150,'%','Acrescenta a segunda harmônica'),
        ('Round','Suavidade',0,150,'%','Arredonda o estalo da caixa'),
        ('Open','Abertura',0,100,'%','Clareza adaptativa dos médios e agudos'),
        ('Contour','Contorno H3',0,100,'%','0% neutro · 100% curva de ataque do H3')],
    'Mix e saída': [
        ('Mix','Mistura',0,100,'%','Proporção do sinal processado'),
        ('PreA','Pré A',-15,5,'dB','Nível do original'),
        ('PreB','Pré B',-15,5,'dB','Nível do processado e do Delta'),
        ('Output','Saída',-15,0,'dB','Ganho comum a todos os modos de escuta'),
        ('Bass','Cauda grave',45,300,'ms','Janela de decaimento do grave'),
        ('High','Cauda aguda',12,140,'ms','Janela dos pratos e cordas'),
        ('Quality','Resolução',1,3,'','Número de janelas de análise'),
        ('Studio','Studio',0,1,'','1 ativa os ajustes de instrumentos')],
    'Ember': [
        ('Drive','Drive',0,42,'dB','Intensidade da saturação'),
        ('Even','Pares',0,200,'%','Força de H2, H4 e H6'),
        ('Odd','Ímpares',0,125,'%','Força de H3, H5 e H7'),
        ('Phase','Polaridade',-100,100,'%','No centro os pares se anulam'),
        ('Sag','Compressão',0,15,'dB','Recuo do drive após golpes fortes'),
        ('LowCut','Graves limpos',0,550,'Hz','Preserva o grave da distorção'),
        ('Tone','Teto de brilho',1200,20000,'Hz','Suaviza os agudos gerados'),
        ('Lift','Compensação',0,100,'%','Recupera nível ao saturar'),
        ('Mix','Mistura',0,100,'%','Combina o sinal limpo e o saturado'),
        ('Output','Saída Ember',-24,6,'dB','Ganho final da cadeia')],
    'Harmônicos': [
        (f'H{i}',f'H{i}  ·  '+label,0,100,'%',hint)
        for i,(label,hint) in enumerate([
            ('Corpo','Oitava acima da fundamental'),('Densidade','Compressão e presença'),
            ('Cor','Pode cancelar parte de H2'),('Grão','Textura nos médios'),
            ('Vidro','Contornos mais complexos'),('Fio','Aresta nas notas e acordes')],2)]
}
MODES = {'Studio':['B · Processado','A · Original','Delta','Transientes','Tonal','Anterior'],
         'Ember':['Processado','Original','Delta','Só pares','Só ímpares']}

# Physical scales for the suite. Center and HiFiTube recovery are logarithmic.
def groups(name):
    if name=='Atlas':
        return {k:PAGES[k] for k in ('Ataque','Instrumentos','Mix e saída')}
    if name=='Ember':
        return {k:PAGES[k] for k in ('Ember','Harmônicos')}
    if name=='Planar':
        return {'Ataque':PAGES['Ataque'],'Mix e saída':[
            s for s in PAGES['Mix e saída'] if s[0] not in ('PreA','PreB','Studio')]+[
                ('Room','Peso da sala',0,100,'%','Prioridade para ressonâncias em 73 e 132 Hz')]}
    data = {
        'Tube': [('Drive','Drive',0,36,'dB'),('Even','Pares',0,100,'%'),('Odd','Ímpares',0,100,'%'),
                 ('Bias','Polaridade',-100,100,'%'),('Weight','Peso',-8,8,'dB'),('Air','Brilho',-9,6,'dB')],
        'HiFiTube':[('Drive','Drive',0,24,'dB'),('Feedbk','Realimentação',0,100,'%'),
                    ('Recover','Recuperação',5,150,'ms'),('Bass','Graves',-6,6,'dB'),('Treble','Agudos',-6,6,'dB'),
                    ('Tone','Tonalidade',0,1,''),('Bypass','Som limpo',0,1,'')],
        'TubeColor':[('Tube','Válvula',0,3,''),('Drive','Drive',0,24,'dB'),('Bias','Polarização',0,30,'%')],
        'Impact':[('Attack','Ataque',0,15,'dB'),('TailCut','Corte da cauda',0,18,'dB'),('Speed','Resposta',.05,4,'ms'),
                  ('Body','Corpo',8,100,'ms'),('Recover','Recuperação',50,400,'ms'),('Sense','Sensibilidade',0,100,'%')],
        'Transient':[('Attack','Ataque',0,3,'dB'),('TailCut','Corte da cauda',0,2,'dB')],
        'Snap':[('Snap','Estalo',0,9,'dB'),('Damp','Corte da cauda',0,18,'dB'),('Center','Centro',35,8000,'Hz'),
                ('WidthQ','Foco',.55,4.55,'Q'),('Window','Ataque',4,60,'ms'),('Memory','Memória',40,320,'ms')],
        'AutoSnap':[('Snap','Ataque',0,10,'dB'),('Damp','Corte da cauda',0,18,'dB'),
                    ('Sense','Sensibilidade',0,100,'%'),('Floor','Piso',-90,-30,'dB'),
                    ('Window','Janela',6,55,'ms'),('Memory','Memória',40,320,'ms')],
    }[name]
    data.append(('Mix','Mistura',0,100,'%'))
    if name!='Transient':
        lo,hi={'Tube':(-15,3),'HiFiTube':(-24,6),'TubeColor':(-24,24)}.get(name,(-15,0))
        data.append(('Output','Saída',lo,hi,'dB'))
    hints={s[0]:s[-1] for page in PAGES.values() for s in page}
    hints.update(Feedbk='Reduz a coloração com realimentação negativa',Recover='Tempo de retorno após o golpe',
                 Attack='Ganho no início da nota',TailCut='Reduz o decaimento',Damp='Reduz o decaimento',
                 Center='Frequência central da banda',WidthQ='Valores altos estreitam a faixa',
                 Memory='Duração do corte da cauda',Window='Tempo de destaque do ataque',
                 Tone='Aplica os controles de graves e agudos',Bypass='Compara com o sinal limpo',
                 Tube='Família de válvula',Bias='Polarização da curva',Weight='Graves antes da saturação',
                 Air='Agudos depois da saturação',Speed='Rapidez do detector',Body='Tempo de sustentação',
                 Bass='Tonalidade dos graves',Treble='Tonalidade dos agudos',Output='Ganho de saída',
                 Even='Intensidade dos harmônicos pares',Odd='Intensidade dos harmônicos ímpares')
    return {'Parâmetros':[(*s,hints[s[0]]) for s in data]}


def choices(name,key):
    if name=='Ember' and key=='Tone':
        return None
    if key=='Listen':
        return MODES['Ember'] if name=='Ember' else (MODES['Studio'] if name=='Atlas' else
            ['Planar','Original','Delta','Transientes','Tonal','Anterior'])
    return {'Tube':['6A2','6J1 / EF95','5654 / 6AK5','6J4 / EF94'],'Quality':['1 janela','2 janelas','3 janelas'],
            'Tone':['Desligado','Ligado'],'Studio':['Legado','Studio'],'Bypass':['Processado','Original']}.get(key)
