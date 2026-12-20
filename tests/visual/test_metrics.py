"""Synthetic validation of metrics. No native parity follows from passing these tests."""
import json
from pathlib import Path
import sys
import tempfile
import unittest

import numpy as np
from PIL import Image, ImageCms

TOOLS = Path(__file__).resolve().parents[2] / 'tools'
sys.path[:0] = [str(TOOLS/'visual-diff'),str(TOOLS/'parameter-fitting')]
from compare import compare, load, measure
from suite import suite
from switch_motion import extract, fit, motion_error, step, timing


class CompareTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        for d in ('native','vulkan'):
            (self.root/d).mkdir()
        self.ref = self.root / 'native/button.png'
        self.out = self.root / 'vulkan/button.png'
        self.directory = self.root / 'report'
        self.meta = dict(component='button',appearance='light',state='normal',colorSpace='sRGB',
                         frame=[4,4,8,8],scale=2,width=32,height=32,baseline=10,
                         background='#000000', controlSize='regular',active=True)
        self.image = np.zeros((32,32,3), dtype=np.uint8)
        self.image[8:24, 8:24] = 255
        for path in (self.ref,self.out):
            Image.fromarray(self.image).save(path)
        self.ref.with_suffix('.json').write_text(json.dumps(dict(self.meta,osBuild='25F84')))
        self.sidecar()

    def sidecar(self,**values):
        data = dict(self.meta,targetBuild='25F84')
        data.update(values)
        self.out.with_suffix('.json').write_text(json.dumps(data))

    def result(self):
        return compare(self.ref,self.out,self.directory)

    def test_equal_and_profile(self):
        icc = ImageCms.ImageCmsProfile(ImageCms.createProfile('sRGB')).tobytes()
        Image.fromarray(self.image).save(self.ref,icc_profile=icc)
        r = self.result()
        self.assertEqual(r['status'],'identical normalized pixels')
        self.assertEqual(r['ssim'],1.)
        self.assertEqual(r['changed_pixels'],0)
        self.assertEqual(r['edge_max_px'],0.)
        self.assertEqual(r['delta_e_2000_max'],0.)
        self.assertEqual(np.asarray(Image.open(self.directory/'heatmap.png')).max(),0)

    def test_all_pixels_including_border(self):
        self.image[0,0] = [255,0,0]
        Image.fromarray(self.image).save(self.out)
        r = self.result()
        self.assertEqual(r['changed_pixels'],1)
        self.assertEqual(r['absolute_sum'],255)
        self.assertEqual(r['mae'],255/(32*32*3))
        self.assertLess(r['ssim'],1.)
        self.assertGreater(r['delta_e_2000_max'],30)
        self.assertTrue(np.asarray(Image.open(self.directory/'heatmap.png'))[0,0].any())
        self.assertEqual(np.asarray(Image.open(self.directory/'overlay.png'))[0,0,0],128)

    def test_unmatched_conditions_and_missing_baseline(self):
        self.sidecar(appearance='dark',targetBuild='other',baseline=None)
        r = self.result()
        self.assertEqual(len(r['blockers']),3)
        self.assertEqual(r['status'],'validation pending')

    def test_optical_geometry_must_match(self):
        for key, value in dict(photoViewport=[140,120,320,160], frontRadius=22,
                               frontFrame=[150,72,136,64]).items():
            self.sidecar(**{key:value})
            self.assertIn('different or missing '+key, self.result()['blockers'])

    def test_baseline_and_frame_in_physical_pixels(self):
        self.sidecar(frame=[5,4,8,8],baseline=10.75)
        r = self.result()
        self.assertEqual(r['baseline_error_px'],1.5)
        self.assertEqual(r['frame_max_px'],2.)
        self.assertEqual(r['status'],'outside tolerance')

    def test_edge_and_ssim(self):
        r,_ = measure(self.image,np.roll(self.image,3,axis=1))
        self.assertGreaterEqual(r['edge_max_px'],3.)
        self.assertLess(r['ssim'],.99)
        r,_ = measure(self.image,np.zeros_like(self.image))
        self.assertIsNone(r['edge_max_px'])

    def test_refuse_resizing_and_alpha(self):
        Image.fromarray(self.image[1:]).save(self.out)
        with self.assertRaisesRegex(ValueError,'resizing'):
            self.result()
        Image.new('RGBA',(32,32),(0,0,0,254)).save(self.out)
        with self.assertRaisesRegex(ValueError,'opaque'):
            load(self.out)

    def test_suite_reports_missing(self):
        Image.fromarray(self.image).save(self.ref.parent/'toggle.png')
        r = suite(self.ref.parent,self.out.parent,self.directory)
        self.assertEqual((r['selected_count'],r['passed_count']),(2,1))
        self.assertEqual(r['cases']['toggle']['status'],'missing candidate')


class MotionTests(unittest.TestCase):
    def test_model_recovery(self):
        t = np.arange(-1,61)/60.
        p = np.column_stack((151+18*step(t,13,.7,.03),np.full_like(t,80)))
        r = fit(t,p)
        self.assertAlmostEqual(r['omega_rad_s'],13.,places=2)
        self.assertAlmostEqual(r['damping_ratio'],.7,places=3)
        self.assertAlmostEqual(r['delay_s'],.03,places=3)
        self.assertTrue(motion_error(t,p,t,p)['within_tolerance'])
        delayed = p.copy()
        delayed[3:] = p[:-3]
        delayed[:3] = p[0]
        self.assertFalse(motion_error(t,p,t,delayed)['within_tolerance'])

    def test_timing_is_not_first_crossing(self):
        t = np.arange(6)/60.
        p = np.column_stack(([0,1,10,12,10,10],np.zeros(6)))
        self.assertEqual(timing(t,p)['settled_s'],4/60.)
        with self.assertRaisesRegex(ValueError,'span'):
            motion_error(t,p,t[:-1],p[:-1])

    def test_native_take(self):
        directory = TOOLS.parent/'reference/recordings/toggle'
        _,t,p,samples = extract(directory)
        self.assertEqual(len(samples),28)
        self.assertEqual(p[0,0],151)
        self.assertEqual(p[-1,0],169)
        self.assertAlmostEqual(timing(t,p)['settled_s'],.264244247,places=6)


if __name__ == '__main__':
    unittest.main()
