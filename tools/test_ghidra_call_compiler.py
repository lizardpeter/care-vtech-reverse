#!/usr/bin/env python3
"""Call compiler tests, with an optional check of the committed corpus."""
from pathlib import Path
import hashlib
import unittest
from generate_ghidra_call_cpp import compile_calls, signature

LEAF="""uint FUN_000001(uint param_1)
{
 DAT_002000 = param_1;
 return param_1;
}
"""
CALLER="""uint FUN_000002(uint param_1)
{
 uint uVar1;
 if (param_1 == 0) {
   uVar1 = FUN_000001(3);
 } else {
   uVar1 = FUN_000001(param_1);
 }
 DAT_002001 = uVar1;
 return uVar1;
}
"""
PARENT="""uint FUN_000003(uint param_1)
{
 return FUN_000002(param_1);
}
"""
BINDINGS={1:('uint',['uint'],'bulk')}

class CallCompilerTests(unittest.TestCase):
    def test_leaf_and_branching_chain(self):
        code,meta=compile_calls(1,LEAF,{},require_calls=False)
        self.assertEqual(meta['arity'],1)
        self.assertEqual(meta['return_type'],'uint')
        self.assertEqual(meta['ram'],[0x2000])
        code,meta=compile_calls(2,CALLER,BINDINGS)
        self.assertEqual(meta['callees'],['0x000001','0x000001'])
        self.assertEqual(meta['ram'],[0x2001])
        self.assertEqual(meta['sha256'],hashlib.sha256(CALLER.encode()).hexdigest())
        self.assertIn('fn_000001(s, Args{static_cast<Word>(3)})',code)
        self.assertIn('if(!call_1.ok) return {};',code)
        with self.assertRaises(ValueError):
            compile_calls(3,PARENT,BINDINGS)
        code,meta=compile_calls(3,PARENT,{**BINDINGS,2:('uint',['uint'],'bulk')})
        self.assertEqual(meta['callees'],['0x000002'])
        self.assertIn('return {true,static_cast<Word>(call_1.value)};',code)

    def test_fail_closed(self):
        for body in (
            CALLER.replace('FUN_000001(3)','FUN_000001()'),
            CALLER.replace('FUN_000001(3)','FUN_000004(3)'),
            CALLER.replace('FUN_000001(3)','FUN_000002(3)'),
            CALLER.replace('uVar1 = FUN_000001(param_1);','FUN_000001(param_1);'),
            CALLER.replace('param_1 == 0','DAT_002199 != -1'),
            CALLER.replace('param_1 == 0','param_1 + 1 == 0'),
            CALLER.replace('param_1 == 0','param_1 * 2 == 0'),
            CALLER.replace('uint param_1','uint *param_1'),
            CALLER.replace('return uVar1;','return in_r1;'),
            CALLER.replace('return uVar1;','return;'),
        ):
            with self.subTest(body=body):
                with self.assertRaises(ValueError):
                    compile_calls(2,body,BINDINGS)
        with self.assertRaises(ValueError):
            compile_calls(2,CALLER,{1:('void',['uint'],'bulk')})

    def test_original_forwarding_body(self):
        # Exact original Ghidra text (including whitespace).
        source="\nvoid FUN_024364(void)\n\n{\n  FUN_026e62();\n  return;\n}\n\n"
        code,meta=compile_calls(0x024364,source,{0x026E62:('undefined2',[],'direct')})
        self.assertIn('direct::fn_026E62(native_memory, direct::Args{})',code)
        self.assertEqual(meta['callees'],['0x026E62'])
        self.assertEqual(meta['arity'],0)
        self.assertEqual(meta['return_type'],'void')
        corpus=Path(__file__).resolve().parents[1]/'analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz'
        if corpus.is_file():
            from generate_ghidra_simple_cpp import original_functions
            originals=dict(original_functions(corpus))
            self.assertEqual(originals[0x024364],source)
            ret,params,_=signature(0x026E62,originals[0x026E62])
            self.assertNotEqual(ret,'void')
            self.assertEqual(params,[])

if __name__=='__main__':
    unittest.main()
