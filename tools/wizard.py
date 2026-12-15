"""A local interview without device writes, network access or audio."""
from tools.library import lookup, options
from tools.guide import panel_support
from stack import load_profile, validate, write_local


def ask(title,options):
    print('\n'+title)
    for i,name in enumerate(options,1):
        print(f'  {i}. {name}')
    while True:
        answer=input('Numero [1]: ').strip() or '1'
        if answer.isdigit() and 1<=int(answer)<=len(options):
            return int(answer)-1
        print('Escolha uma das opcoes acima.')


def finish(profile,slug):
    write_local(validate(profile),slug)
    if panel_support(profile):
        print('Atlas e Ember compartilham as mesmas DLLs entre saidas. Ajuste o perfil por conexao.')
        print('Apos instalar, use python stack.py scope e abra Perfis, Atlas ou Ember.')
    else:
        print('Esta variante usa outra cadeia. Para os paineis completos, crie uma copia de neutral.')
    print(f'Confira com python stack.py guide local/{slug}.json')
    print(f'Compare com a base usando python stack.py probe local/{slug}.json')
    print('Antes de instalar, localize a saida com python stack.py doctor.')


def interview(slug):
    print('Sem reproducao. Usamos um nome local, sem guardar o GUID ou o login.')
    model=input('Modelo do fone ou caixa e conexao (ex.: HD 560S por P2): ').strip()
    route=ask('Qual e o caminho do som?',[
        'Fone por cabo ou DAC','Bluetooth / DSP integrado','Caixas','Nao sei'])
    if route==1:
        print('Anote modo ANC, codec e EQ do fabricante. Compare sempre no mesmo modo.')
    if route==2:
        print('Use pouco subgrave. Um vale acustico nao se resolve aumentando o ganho.')
    if ask('Ha dor ou desconforto agora?',['Nao','Sim']):
        print('Pause a escuta. Apenas testes offline por enquanto.')
    matches=options(['wired','bluetooth','speakers',None][route])
    if matches:
        choice=ask('Usar uma base existente? Confirme modelo e conexao.',[
            'Criar um ajuste novo sobre neutral']+[label for _,label in matches])
        if choice:
            key=matches[choice-1][0]
            card=lookup(key)
            print(card['notes'])
            print(card['profiles'][key]['purpose'])
            finish(load_profile(key),slug)
            return
    elif route==1:
        print('Nenhum perfil Bluetooth confirmado. Comece em neutral.')
    priority=ask('Primeiro objetivo para A/B',[
        'Ponto de partida leve','Mais ataque','Reduzir aspereza de notas sustentadas',
        'Mais definicao do baixo','Voz central mais presente','Realcar pratos',
        'Cor harmonica no corpo da caixa','Distorcao no sinal inteiro'])
    changes=[{},dict(Impact=.5),dict(Guitar=.48),
             dict(BassDef=.25 if route==2 else .4),dict(Voice=.34),
             dict(Cymbal=.28),dict(Even=.35),dict(Mix=0)]
    profile=load_profile('neutral')
    profile['chain'][0]['params'].update(changes[priority])
    print('Variacao em relacao a base:',changes[priority])
    if priority==7:
        profile['chain'][1]['params']['Output']=.6
        print('Atlas com Mix zero. Ember desligado, pronto para ativar pelo Afterglow com saida reduzida.')
    print('Perfil para',model or slug)
    finish(profile,slug)
