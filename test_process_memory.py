import tempfile
import unittest
from pathlib import Path
from resources import process_memory_kib


class ProcessMemoryTests(unittest.TestCase):
    def test_rollup(self):
        with tempfile.TemporaryDirectory() as d:
            proc = Path(d)
            (proc / '123').mkdir()
            (proc / '123' / 'smaps_rollup').write_text(
                'Rss: 12000 kB\nPss: 7000 kB\nPrivate_Clean: 100 kB\nPrivate_Dirty: 2000 kB\n')
            self.assertEqual(process_memory_kib(123, proc), {'rss': 12000, 'pss': 7000, 'uss': 2100})

    def test_missing(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertEqual(process_memory_kib(123, Path(d)), {'rss': None, 'pss': None, 'uss': None})

    def test_partial(self):
        with tempfile.TemporaryDirectory() as d:
            proc = Path(d)
            (proc / '123').mkdir()
            (proc / '123' / 'smaps_rollup').write_text('Rss: 12000 kB\nPrivate_Clean: 100 kB\n')
            self.assertEqual(process_memory_kib(123, proc), {'rss': 12000, 'pss': None, 'uss': None})
