#!/usr/bin/env python3
"""Compile and execute the scalar translator against actual Ghidra ROM source."""
from __future__ import annotations
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile
import tarfile
import unittest
from generate_ghidra_scalar_cpp import compile_scalar, compile_fixed_loop, parenthesize
from generate_ghidra_simple_cpp import compile_fn

ROOT=Path(__file__).resolve().parents[1]
CORPUS=ROOT/'analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz'


class ScalarCompilerTests(unittest.TestCase):
    def read_original(self, archive, addr):
        item=archive.extractfile(f'functions/{addr:06X}.c')
        self.assertIsNotNone(item)
        return item.read().decode('utf-8')

    def test_real_originals_compile_and_execute(self):
        compiler=shutil.which('g++-14') or shutil.which('g++')
        self.assertIsNotNone(compiler, 'A C++26 compiler is required')
        with tarfile.open(CORPUS,'r:gz') as archive:
            originals={addr:self.read_original(archive,addr)
                       for addr in (0x00DCF2,0x014C09,0x025CB9,0x028758)}
        generated=[]
        for addr,source in originals.items():
            translated,metadata=compile_scalar(addr,source)
            self.assertEqual(metadata['sha256'],
                             hashlib.sha256(source.encode()).hexdigest())
            self.assertIn(f'fn_{addr:06X}',translated)
            generated.append(translated)
        program='''#include <array>
#include <cstdint>
#include <span>
using Word=std::uint16_t;
using Args=std::array<Word,4>;
struct State {std::span<Word> object;std::span<Word> ram;};
struct Result {bool ok{};Word value{};};
'''
        program+='\n'.join(generated)
        program+='''
int main() {
 std::array<Word,1> objects{};
 std::array<Word,0x10000> memory{};
 State state{objects,memory};
 if(!fn_00DCF2(state,{1}).value||memory[0x2019]!=1)return 1;
 if(!fn_00DCF2(state,{2}).value||memory[0x2019]!=2)return 2;
 if(fn_00DCF2(state,{0}).value||memory[0x2019]!=2)return 3;
 if(!fn_014C09(state,{0xAB,1,0}).ok||memory[0x22DB]!=0xAB)return 4;
 if(!fn_014C09(state,{0xCD,1,1}).ok||memory[0x22DC]!=0xCD)return 5;
 if(!fn_014C09(state,{0xEF,2,0}).ok||memory[0x22DD]!=0xEF)return 6;
 if(!fn_014C09(state,{0xAD,2,1}).ok||memory[0x22DE]!=0xAD)return 7;
 memory[0x3D23]=0xFFFF;memory[0xBC19]=1;memory[0xBC08]=1;
 memory[0x3D2E]=0xFFFF;
 if(!fn_025CB9(state,{}).ok || memory[0x3D23]!=0xF02B ||
    memory[0x3D2E]!=0xFFFF)return 8;
 // Original 0x028758 uses an inclusive final base index of 0x400.
 // Preserve its actual word-store footprint, including 0x3000..0x3003.
 memory.fill(0x1234);
 if(!fn_028758(state,{}).ok)return 10;
 for(std::uint32_t i=0;i<memory.size();++i) {
   const Word expected=(i>=0x2C00 && i<=0x3003)?0xFFFF:0x1234;
   if(memory[i]!=expected)return 11;
 }
 std::array<Word,0x3003> short_bank{};short_bank.fill(0xCAFE);
 State short_state{objects,short_bank};
 if(fn_028758(short_state,{}).ok)return 12;
 for(auto w:short_bank)if(w!=0xCAFE)return 13;
 std::array<Word,8> tiny{};State invalid{objects,tiny};
 if(fn_025CB9(invalid,{}).ok)return 9;
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as temp:
            directory=Path(temp)
            src=directory/'scalar.cpp'
            src.write_text(program,encoding='utf-8')
            for settings in [[],['-O1','-g','-fsanitize=address,undefined',
                                  '-fno-omit-frame-pointer']]:
                binary=directory/('sanitized' if settings else 'release')
                cmd=[compiler,'-std=c++26','-Wall','-Wextra','-Werror',
                     '-pedantic',*(settings or ['-O2']),str(src),'-o',str(binary)]
                built=subprocess.run(cmd,capture_output=True,text=True,check=False)
                self.assertEqual(built.returncode,0,built.stderr)
                ran=subprocess.run([str(binary)],capture_output=True,text=True,
                                   check=False)
                self.assertEqual(ran.returncode,0,ran.stderr)

    def test_fixed_loop_rejects_unproven_variations(self):
        with tarfile.open(CORPUS,'r:gz') as archive:
            original=self.read_original(archive,0x028758)
        _, metadata=compile_fixed_loop(0x028758,original)
        self.assertEqual(metadata['kind'],['bounded_word_loop'])
        self.assertEqual(metadata['ram'],list(range(0x2c00,0x3004)))
        for old,new in [('0xfffb','0xfffc'),('0x401','0xffff'),
                        ('DAT_002c03','DAT_00ffff'),
                        ('0xffff;','0x10000;'),('[uVar2]','[uVar3]'),
                        ('CARRY2','SCARRY2')]:
            self.assertIn(old,original)
            with self.subTest(old=old,new=new), self.assertRaises(ValueError):
                compile_fixed_loop(0x028758,original.replace(old,new,1))

    def test_generated_abi_and_condition_guard(self):
        source = """uint FUN_010001(uint param_1) {
 if (DAT_002010 == param_1) {
   return 1;
 }
 return 0;
}"""
        code, metadata = compile_fn(0x010001, source)
        self.assertEqual(metadata['arity'], 1)
        self.assertEqual(metadata['return_type'], 'uint')
        self.assertEqual(metadata['ram'], [0x2010])
        self.assertIn('s.ram.size() <= 0x2010', code)
        for malformed in (
            source.replace('uint param_1', 'void'),
            source.replace('return 0;', ''),
            source.replace('uint FUN_', 'void FUN_'),
            source.replace('DAT_002010', 'DAT_012010'),
        ):
            with self.subTest(source=malformed):
                with self.assertRaises(ValueError):
                    compile_fn(0x010001, malformed)
        boolean = """bool FUN_010002(bool param_1) {
 return param_1 == 1;
}"""
        code, metadata = compile_scalar(0x010002, boolean)
        self.assertEqual(metadata['arity'], 1)
        self.assertEqual(metadata['return_type'], 'bool')
        self.assertIn('(a[0] != 0)', code)

    def test_generated_branch_bounds_exhaustive(self):
        compiler = shutil.which('g++-14') or shutil.which('g++')
        self.assertIsNotNone(compiler, 'A C++26 compiler is required')
        source = """uint FUN_010001(uint param_1) {
 if (DAT_002010 == param_1) {
   return 1;
 }
 return 0;
}"""
        code, _ = compile_fn(0x010001, source)
        boolean, _ = compile_scalar(0x010002, """bool FUN_010002(bool param_1) {
 return param_1 == 1;
}""")
        program = '''#include <array>
#include <cstdint>
#include <span>
using Word=std::uint16_t;
using Args=std::array<Word,4>;
struct State {std::span<Word> object;std::span<Word> ram;};
struct Result {bool ok{};Word value{};};
''' + code + boolean + '''
int main() {
 std::array<Word,1> object{};
 std::array<Word,0x2011> ram{};
 State state{object,ram};
 for(unsigned x=0;x<65536;++x) {
  ram[0x2010]=static_cast<Word>(x);
  const auto hit=fn_010001(state,{static_cast<Word>(x)});
  const auto miss=fn_010001(state,{static_cast<Word>(x+1)});
  const auto truth=fn_010002(state,{static_cast<Word>(x)});
  if(!hit.ok||hit.value!=1||!miss.ok||miss.value!=0)return 1;
  if(!truth.ok||truth.value!=(x!=0))return 2;
 }
 for(unsigned n=0;n<=0x2010;++n) {
  State short_state{object,std::span(ram).first(n)};
  if(fn_010001(short_state,{0}).ok)return 3;
 }
 return 0;
}
'''
        with tempfile.TemporaryDirectory() as temp:
            directory=Path(temp)
            src=directory/'abi.cpp'
            src.write_text(program,encoding='utf-8')
            for settings in [['-O2'],['-O1','-g','-fsanitize=address,undefined',
                                       '-fno-omit-frame-pointer','-no-pie']]:
                binary=directory/'abi'
                built=subprocess.run([compiler,'-std=c++26','-Wall','-Wextra',
                                      '-Werror','-pedantic',*settings,str(src),
                                      '-o',str(binary)],capture_output=True,text=True)
                self.assertEqual(built.returncode,0,built.stderr)
                ran=subprocess.run([str(binary)],capture_output=True,text=True)
                self.assertEqual(ran.returncode,0,ran.stderr)

    def test_guest_shift_and_remainder_operand_bounds(self):
        def original(expression):
            return f"uint FUN_010001(uint param_1) {{\n return {expression};\n}}"
        for compiler in (compile_scalar, compile_fn):
            for expression in (
                'param_1 << 1 + 31', 'param_1 >> 2 * 16',
                'param_1 << 16', 'param_1 << param_1',
                'param_1 % 0', 'param_1 % param_1', 'param_1 % (1 - 1)',
                'param_1 / 0',
            ):
                with self.subTest(compiler=compiler.__name__, expr=expression):
                    with self.assertRaises(ValueError):
                        compiler(0x010001, original(expression))
            for expression in ('param_1 << 15', 'param_1 >> 0', 'param_1 % 3'):
                with self.subTest(compiler=compiler.__name__, expr=expression):
                    code, metadata = compiler(0x010001, original(expression))
                    self.assertEqual(metadata['arity'], 1)
                    self.assertIn('fn_010001', code)

    def test_parser_and_rejection_rules(self):
        self.assertEqual(parenthesize(['1','+','2','*','3']),'(1 + (2 * 3))')
        self.assertEqual(parenthesize(['1','&','3','|','4']),'((1 & 3) | 4)')
        unsupported=[
            'void FUN_010001(undefined2 *param_1) { *param_1 = 2; return; }',
            'void FUN_010001(void) { DAT_003d00 = in_r1; return; }',
            'void FUN_010001(void) { FUN_010002(); return; }',
            'void FUN_010001(void) { while (1) {} return; }',
            'void FUN_010001(void) { DAT_000001 = *param_1; return; }',
            'bool FUN_010001(void) { bool bVar1; return bVar1; }',
        ]
        for original in unsupported:
            with self.subTest(source=original):
                with self.assertRaises(ValueError):
                    compile_scalar(0x010001,original)


if __name__=='__main__':
    unittest.main()
