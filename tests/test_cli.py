"""Проверки CLI, PCM-отсчётов, генераторов и повреждённых WAV."""
import math
import os
import random
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

binary = str(Path(sys.argv[1]).resolve())
checks = 0

def require(condition, description):
    global checks
    if not condition:
        raise AssertionError(description)
    checks += 1

def invoke(args, ok=True):
    result = subprocess.run([binary, *map(str, args)], capture_output=True,
                            text=True, timeout=15)
    require((result.returncode == 0) == ok, (args, result.returncode, result.stdout, result.stderr))
    require('AddressSanitizer' not in result.stderr and 'runtime error:' not in result.stderr,
            ('Ошибка санитайзера', args, result.stderr))
    return result

def write_pcm(path, samples):
    with wave.open(str(path), 'wb') as audio:
        audio.setparams((1, 2, 44100, 0, 'NONE', 'not compressed'))
        audio.writeframes(struct.pack('<' + str(len(samples)) + 'h', *samples))

def read_pcm(path):
    with wave.open(str(path), 'rb') as audio:
        require((audio.getnchannels(), audio.getsampwidth(), audio.getframerate()) == (1, 2, 44100), 'Формат WAV')
        count = audio.getnframes()
        return list(struct.unpack('<' + str(count) + 'h', audio.readframes(count)))

def clamp(value):
    value = max(-32768.0, min(32767.0, value))
    return int(math.floor(value + 0.5) if value >= 0 else math.ceil(value - 0.5))

with tempfile.TemporaryDirectory(prefix='sound_processor_cli_') as temporary:
    os.chdir(temporary)
    require('Использование' in invoke([]).stdout, 'Справка')
    source = [-32768, 32767, 0, 1000, -1000, 4, -5]
    write_pcm('input.wav', source)
    invoke(['-i', 'input.wav', '-o', 'copy.wav'])
    require(read_pcm('copy.wav') == source, 'Копирование WAV без фильтров')
    for factor in [0, 0.5, 1, 2]:
        invoke(['-i', 'input.wav', '-o', 'ampl.wav', '-f', 'ampl', factor])
        require(read_pcm('ampl.wav') == [clamp(v*factor) for v in source], 'Амплитуда и насыщение')
    for peak in [0, 0.5, 1]:
        invoke(['-i', 'input.wav', '-o', 'norm.wav', '-f', 'normalize', peak])
        require(read_pcm('norm.wav') == [clamp(v*(peak*32767/32768)) for v in source], 'Нормализация предельных отсчётов')
    invoke(['-i', 'input.wav', '-o', 'chain.wav', '-f', 'ampl', 2, '-f', 'ampl', 0.5])
    require(read_pcm('chain.wav') == [clamp(clamp(v*2)*0.5) for v in source], 'Порядок фильтров')
    invoke(['-i', 'input.wav', '-o', 'silence.wav', '-f', 'silence', 'sec', 1, 1.01])
    silent = read_pcm('silence.wav')
    require(len(silent) == int(1.01*44100) and silent[:len(source)] == source and not any(silent[len(source):]), 'Тишина за концом сигнала')
    for factor in [0.5, 1, 1.5, 2]:
        invoke(['-i', 'input.wav', '-o', 'stretch.wav', '-f', 'timestretch', factor])
        expected = []
        for index in range(int(math.floor(len(source)*factor+0.5))):
            position = index/factor
            left = int(position)
            fraction = position-left
            value = source[-1] if left+1 >= len(source) else source[left]*(1-fraction)+source[left+1]*fraction
            expected.append(clamp(value))
        require(read_pcm('stretch.wav') == expected, 'Линейная интерполяция')
    for kind, params in [('sin', [440,100]), ('am', [0.5,1000,5,0.5,100]), ('fm', [0.5,1000,5,100,100])]:
        invoke(['-o','generated.wav','-f','generator',kind,*params])
        samples = read_pcm('generated.wav')
        require(len(samples) == 4410, 'Длительность генератора')
        errors=[]
        for index,value in enumerate(samples):
            t=index/44100
            if kind=='sin': expected=32767*math.sin(2*math.pi*440*t)
            elif kind=='am': expected=0.5*32767*(1+0.5*math.sin(2*math.pi*5*t))*math.sin(2*math.pi*1000*t)
            else: expected=0.5*32767*math.sin(2*math.pi*1000*t+20*math.sin(2*math.pi*5*t))
            errors.append(abs(value-clamp(expected)))
        require(max(errors)<=1, 'Отсчёты генератора соответствуют формуле')
    invoke(['-i','missing.wav','-o','out.wav'],ok=False)
    invoke(['-i','input.wav','-o','missing-directory/out.wav'],ok=False)
    for args in [['-i'],['-f'],['--unknown'],['-f','unknown'],['-f','ampl','nan'],['-f','ampl','inf'],['-f','ampl','0.5oops'],['-f','lowpass','3oops'],['-f','generator','sin','440','1e300'],['-f','generator','sin','nan','10'],['-f','generator','fm','0.5','1000','0','100','10']]:
        invoke(args,ok=False)
    write_pcm('empty.wav',[])
    invoke(['-i','empty.wav','-o','empty-copy.wav'])
    require(read_pcm('empty-copy.wav') == [],'Пустой WAV')
    raw=Path('input.wav').read_bytes()
    damaged=[raw[:i] for i in [0,1,12,20,36,43,len(raw)-1]]
    for offset,format_,value in [(4,'I',0xffffffff),(16,'I',15),(16,'I',0xffffffff),(20,'H',3),(22,'H',2),(24,'I',48000),(28,'I',1),(32,'H',1),(34,'H',8),(40,'I',3),(40,'I',0xffffffff)]:
        mutated=bytearray(raw);struct.pack_into('<'+format_,mutated,offset,value);damaged.append(bytes(mutated))
    for index,data in enumerate(damaged):
        Path('damaged.wav').write_bytes(data)
        invoke(['-i','damaged.wav','-o','out.wav'],ok=False)
    # Формат fmt с допустимым расширением также должен читаться.
    extended=bytearray(raw[:36]+b'\x00\x00'+raw[36:])
    struct.pack_into('<I',extended,16,18);struct.pack_into('<I',extended,4,len(extended)-8)
    Path('extended.wav').write_bytes(extended)
    invoke(['-i','extended.wav','-o','extended-out.wav'])
    require(read_pcm('extended-out.wav') == source,'Расширенный fmt')
    # Воспроизводимые случайные отсчёты для сравнения сглаживания с прямой формулой.
    rng=random.Random(27)
    for size in [1,2,7,31]:
        data=[rng.randint(-32768,32767) for _ in range(size)]
        write_pcm('random.wav',data)
        for window in [1,3,9,21]:
            invoke(['-i','random.wav','-o','smooth.wav','-f','lowpass',window])
            expected=[clamp(sum(data[min(size-1,max(0,index+shift))] for shift in range(-window//2+1,window//2+1))/window) for index in range(size)]
            require(read_pcm('smooth.wav') == expected,'Скользящее среднее: контрольные отсчёты')

print(f'CLI: {checks} checks passed')
