"""Tests of the kit and the preview: python test_sdk.py. Takes about a minute."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SDK = Path(__file__).resolve().parent
sys.path.insert(0, str(SDK))
import kit  # noqa: E402

EXAMPLES = SDK/'examples'
LIST = 'static const char *const t[]={"x"}; e->list(t,1,0);'
BROKEN = {  # one mistake each, and what play.py has to say
    'draw(': 'static uint16_t p[1920]; e->draw(300,0,40,4,p,1);',
    'last tile': 'static uint16_t p[1920]; e->draw(0,0,320,6,p,0);',
    'list(': 'static const char *const t[]={"x"}; e->list(t,1,1);',
    'on the stack': 'int s; e->fetch(0,e->memory,4,&s);',
    'outside the --assets': 'static int s; e->fetch(9999999,e->memory,4,&s);',
    'past the end of e->memory.': '((char *)e->memory)[e->memory_size]=0;',
    'lowercase': 'int v=1; e->save("Best Score",&v,sizeof v);',
    'B6_PLAY_TONE': 'e->service(B6_PLAY_TONE,B6_NOTE(50,10));',
    'needs --game': 'e->service(B6_FULL_SCREEN,1);',
}


def run(*args):
    return subprocess.run([sys.executable, *map(str, args)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)


class Kit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.folder = tempfile.TemporaryDirectory()
        cls.tmp = Path(cls.folder.name)
        cls.world = EXAMPLES/'scroll-world/world.bin'
        if not cls.world.exists():
            run(EXAMPLES/'scroll-world/make_world.py')

    @classmethod
    def tearDownClass(cls):
        cls.folder.cleanup()

    def app(self, name, body):
        path = self.tmp/(name + '.c')
        path.write_text('#include "b6_app.h"\n#include <stddef.h>\n'
                        'int b6_event(const b6_event_t *e) { if (e->key==B6_LEAVE) return B6_CLOSE; ' + body + ' return 0; }\n')
        return path

    def test_build_and_source(self):
        dist = self.tmp/'dist'
        for name in ('hello', 'rally', 'stopwatch', 'music-remote'):
            kit.build(EXAMPLES/name/'main.c', name, 'dev.' + name, output=dist)
        kit.build(EXAMPLES/'scroll-world/main.c', 'World', 'dev.world', 2, 1, dist, assets=self.world, memory=512)
        self.assertEqual(kit.make_source(self.tmp/'source', dist), 5)
        with self.assertRaisesRegex(ValueError, 'exists already'):
            kit.make_source(self.tmp/'source', dist)
        raw = (dist/'dev.world.b6dev').read_bytes()
        for at in (90, len(raw)//2, len(raw)-1):  # code, and two blocks of the assets
            bad = bytearray(raw)
            bad[at] ^= 1
            with self.assertRaisesRegex(ValueError, 'damaged'):
                kit.inspect(bytes(bad))
        with self.assertRaises(ValueError):
            kit.inspect(raw[:-1])

    def test_bad_names(self):
        for ident in ('game', 'dev.', 'dev.Game', 'dev.a_b', 'dev.a.', 'dev.' + 'a'*28):
            with self.assertRaises(ValueError, msg=ident):
                kit.identity(ident, 'Game', 1)
        for name, version in ((' x', 1), ('', 1), ('x'*32, 1), ('é', 1), ('x', 0), ('x', 256)):
            with self.assertRaises(ValueError):
                kit.identity('dev.x', name, version)

    def test_arithmetic(self):
        """Fractions, 64-bit division and block copies need no extra files."""
        source = self.app('sums', '''static struct { float f; double d; long long q; int big[40]; } a,b;
            volatile float half=.5f; volatile long long n=1000000007LL*e->ms;
            a.f=e->ms*half; a.d=a.f/3; a.q=n/7; b=a; e->save("sums",&b,sizeof b); ''' + LIST)
        kit.build(source, 'Sums', 'dev.sums', output=self.tmp/'sums')
        done = run(SDK/'play.py', source, '--keys', 'wait:100')
        self.assertEqual(done.returncode, 0, done.stdout)

    def test_examples_play(self):
        jobs = [('hello', ()), ('rally', ('--game',)), ('stopwatch', ()), ('music-remote', ()),
                ('scroll-world', ('--game', '--assets', self.world)), ('scroll-world', ('--game', '--assets', self.world, '--no-memory'))]
        with ThreadPoolExecutor(3) as pool:
            for (name, _), done in zip(jobs, pool.map(lambda j: run(
                    SDK/'play.py', EXAMPLES/j[0]/'main.c', *j[1], '--keys', 'wait:300 shot:a rand:20000 menu', '--shots', self.tmp/j[0]), jobs)):
                self.assertEqual(done.returncode, 0, name + '\n' + done.stdout)
                self.assertIn(' 0 problems', done.stdout)
                self.assertGreater((self.tmp/name/'a.png').stat().st_size, 200)

    def test_mistakes_are_found(self):
        def check(item):
            index, (words, body) = item
            return words, run(SDK/'play.py', self.app(f'bad{index}', body), '--assets', self.world, '--keys', 'wait:50')
        with ThreadPoolExecutor(3) as pool:
            for words, done in pool.map(check, enumerate(BROKEN.items())):
                self.assertEqual(done.returncode, 1, words + '\n' + done.stdout)
                self.assertIn(words, done.stdout)

    def test_saves_stay(self):
        saves = self.tmp/'saves'
        for keys in ('select select', 'wait:10'):
            self.assertEqual(run(SDK/'play.py', EXAMPLES/'hello/main.c', '--saves', saves, '--keys', keys).returncode, 0)
        self.assertEqual((saves/'r-count.sav').read_bytes(), b'\2\0\0\0')


if __name__ == '__main__':
    unittest.main()
