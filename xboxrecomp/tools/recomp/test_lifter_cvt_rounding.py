"""cvtss2si rounds as MXCSR says (to nearest), cvttss2si truncates. Both used to be a C cast, so Need for Speed: Hot
Pursuit 2 looked for the road one grid cell away and reset the car every second. pushal/popal were no-ops."""
import unittest

from .test_lifter_sse import Lifter, Operand, _insn, _mem


class CvtRoundingTest(unittest.TestCase):
    def _cvt(self, m):
        return Lifter().lift_instruction(_insn(m, "", [Operand(type="reg", reg="eax"), _mem("ecx", 0, 4)]))[0]

    def test_rounding(self):
        self.assertIn("MMX_CVT_F2I(MEMF(ecx), 0)", self._cvt("cvtss2si"))
        self.assertIn("MMX_CVT_F2I(MEMF(ecx), 1)", self._cvt("cvttss2si"))

    def test_push_all_pop_all(self):
        push, = Lifter().lift_instruction(_insn("pushal", "", []))
        pop, = Lifter().lift_instruction(_insn("popal", "", []))
        self.assertEqual((push.count("PUSH32("), pop.count("POP32(")), (8, 7))


if __name__ == "__main__":
    unittest.main()
