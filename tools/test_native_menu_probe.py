#!/usr/bin/env python3
"""End-to-end native menu diagnostic tests. Synthetic data, not retail ROM."""
import array
import pathlib
import subprocess
import sys
import tempfile

def main():
    exe=pathlib.Path(sys.argv[1]).resolve()
    r=array.array('H',[0])*0x300000
    for i in range(39):
        m=(i*7)%39; a=0x2C9B4+i*10
        r[a]=m
        r[0xADA7+2*m]=3
        r[0xADA8+2*m]=0x1000+0x30*m
        if m==0x1d:r[a+1]=2;r[a+2]=0xD000
    r[0x2D000:0x2D004]=array.array('H',[0xB4D4,2,0xD0C1,0])
    r[0xB4D4:0xB4DA]=array.array('H',[15,1,0xB100,0xB102,0x2105,0xB104])
    r[0xB100:0xB106]=array.array('H',[1,0x86EE,1,0x8744,1,0x8B5C])
    r[0x2D0C1:0x2D0C6]=array.array('H',[0x8003,0x2002,0x1A,0xFFFF,3])
    for i,dest in enumerate([0,0x1a,0x20]):
        a=0x2D0C6+6*i
        r[a:a+6]=array.array('H',[1,2,3,4,2,0xD200+2*i])
        r[0x2D200+2*i:0x2D202+2*i]=array.array('H',[0 if i==0 else 1,dest])
    with tempfile.TemporaryDirectory() as temp:
        fixture=pathlib.Path(temp)/'fixture.bin'
        def write():
            if sys.byteorder=='little':fixture.write_bytes(r.tobytes())
            else:
                copy=r[:];copy.byteswap();fixture.write_bytes(copy.tobytes())
        def run(commands):
            return subprocess.run([str(exe),str(fixture)],input=commands,
                                  text=True,capture_output=True,timeout=10)
        write()
        for commands,expected in [('confirm\n','0xF resource'),
            ('saved\nconfirm\n','0x10 resource'),('down\nconfirm\n','0x1A resource'),
            ('down\ndown\ndown\nconfirm\n','0x20 resource'),
            ('down\nup\nconfirm\n','0xF resource')]:
            result=run(commands)
            assert result.returncode==0,(commands,result.stderr)
            assert expected.lower() in result.stdout.lower(),(commands,result.stdout)
            assert 'Stopped before native mode loading.' in result.stdout
        result=run('down\ndown\ndown\nquit\n')
        assert result.returncode==0
        assert 'selection 2 -> 2; pending sound id 0xc004' in result.stdout.lower()
        for offset,value in [(0x2C9B4+10,0),(0xB4D9,0xFFFF),(0x2D0C5,33)]:
            orig=r[offset];r[offset]=value;write()
            assert run('').returncode==3
            r[offset]=orig
        print('6 native menu CLI paths passed; 3 malformed fixtures rejected')
if __name__=='__main__':
    main()
