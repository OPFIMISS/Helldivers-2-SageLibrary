import json
import tempfile
import unittest
from pathlib import Path

from code_library import ROOT, diagnose, get_code, open_index, search_code, topics


class CodeLibraryTests(unittest.TestCase):
    def test_catalog_paths_and_topic_ids(self):
        catalog = topics()
        self.assertEqual(len(catalog), len({t['id'] for t in catalog}))
        for topic in catalog:
            for path in topic['paths']:
                self.assertTrue((ROOT / path).is_file(), path)
            self.assertTrue(topic['notes'])
            self.assertTrue(topic['game_builds'])

    def test_chinese_search_and_runtime(self):
        result = search_code('MDL迁移', framework='0.4', runtime='bridge')
        self.assertTrue(result['matches'])
        self.assertTrue(any(t['id'] == 'mdl-bsl' for m in result['matches'] for t in m['topics']))

    def test_framework_filter_does_not_claim_05_verified(self):
        result = search_code('MDL', framework='0.5', status='user-verified')
        self.assertEqual(result['matches'], [])
        plan = search_code('SDK20', framework='0.5')
        self.assertTrue(plan['matches'])
        self.assertTrue(all(t['status'] == 'migration-plan' for m in plan['matches'] for t in m['topics']))

    def test_error_diagnosis(self):
        result = diagnose('component 194 of the base is not understood (slots 0); not registered')
        self.assertEqual(result['candidates'][0]['id'], 'defense')
        self.assertTrue(result['candidates'][0]['checks'])

    def test_source_excerpt(self):
        result = get_code('skills/helldivers2-lua-mod/assets/mdl-hellforge/pixel_adapter.lua',
                          'function H.step', before=0, after=8)
        self.assertIn('function H.step', result['code'])
        self.assertEqual(result['end_line'] - result['start_line'], 7)
        self.assertTrue(result['related_paths'])

    def test_boundaries_and_missing_anchor(self):
        for path in ['../AGENTS.md', 'mcp_server.py', '../../app/sdk-shims/build.json']:
            with self.assertRaises(ValueError):
                get_code(path)
        with self.assertRaises(ValueError):
            get_code('docs/code-search.md', 'no_such_function_23948')
        with self.assertRaises(ValueError):
            search_code('MDL', limit=0)

    def test_cache_refreshes_after_document_edit(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / 'docs').mkdir()
            (root / 'skills').mkdir()
            catalog = {'topics': []}
            (root / 'docs/code-catalog.json').write_text(json.dumps(catalog), encoding='utf-8')
            document = root / 'docs/example.md'
            document.write_text('# One\nfirst', encoding='utf-8')
            con = open_index(root)
            con.close()
            document.write_text('# Two\nchanged value', encoding='utf-8')
            result = search_code('changed', root=root)
            self.assertEqual(result['matches'][0]['anchor'], 'Two')


if __name__ == '__main__':
    unittest.main()
