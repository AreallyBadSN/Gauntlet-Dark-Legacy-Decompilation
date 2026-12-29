import struct
import unittest

from tools.gdl.composed_census.r85_wizard_source_probe import source_controls

# The probe rewrites this older form of calc_wizard_pos. The live source is an
# exact match in another form since then, so the probe's input is kept here.
PRE_MATCH_SOURCE = '''void calc_wizard_pos(f32* out)
{
    u8* arr = (u8*)gPlayers;
    f32 count = lbl_80345A40;
    s32 i;

    out[0] = gBossPos[0];
    out[1] = gBossPos[1];
    out[2] = gBossPos[2];

    for (i = 0; i < 4; i++) {
        s32 st;
        u8* p = arr + i * sizeof(Player);
        st = *(s32*)(p + offsetof(Player, state));
        if (st == 1 || st == 8) {
            f32* py = (f32*)(p + offsetof(Player, pos[1]));
            out[0] = out[0] + *(f32*)(p + offsetof(Player, pos[0]));
            out[1] = out[1] + *(f32*)(p + offsetof(Player, pos[1]));
            out[2] = out[2] + *(f32*)(p + offsetof(Player, pos[2]));
            if (lbl_80345A28 == count) {
                out[1] = (f32)(lbl_80345A48 * (f64)*py);
            }
            count = (f32)(count + lbl_80345A28);
        }
    }
    for (i = 0; i < 3; i++) {
        out[i] = out[i] / count;
    }
}'''


class WizardSourceControlsTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.forms = source_controls(PRE_MATCH_SOURCE)

    def test_finite_matrix(self):
        self.assertEqual(len(self.forms), 42)
        for text in self.forms.values():
            self.assertEqual(text.count('{'), text.count('}'))

    def test_existing_fields_only(self):
        text = self.forms['typed_local']
        self.assertIn('p->state', text)
        self.assertIn('f32* py = &p->pos[1];', text)
        self.assertNotIn('offsetof(Player', text)

    def test_correct_literal_widths_and_values(self):
        text = self.forms['typed_literals_7']
        self.assertIn('f32 count = 1.0f;', text)
        self.assertIn('if (1.0 == count)', text)
        self.assertIn('(f32)(2.0 * (f64)*py)', text)
        self.assertIn('(f32)(count + 1.0)', text)
        self.assertEqual(struct.pack('>f', 1.0).hex(), '3f800000')
        self.assertEqual(struct.pack('>d', 1.0).hex(), '3ff0000000000000')
        self.assertEqual(struct.pack('>d', 2.0).hex(), '4000000000000000')

    def test_single_literal_controls_hold_other_names_fixed(self):
        text = self.forms['typed_literals_1']
        self.assertNotIn('lbl_80345A40', text)
        self.assertIn('lbl_80345A28', text)
        self.assertIn('lbl_80345A48', text)


if __name__ == '__main__':
    unittest.main()
