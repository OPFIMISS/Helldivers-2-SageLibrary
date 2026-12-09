import json
import tempfile
import unittest
from pathlib import Path

from sdk_library import environment, search_api


class SdkLibraryTests(unittest.TestCase):
    def test_metadata_exact_symbol_and_cache_refresh(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            sdk = root / 'app/sdk'
            sdk.mkdir(parents=True)
            (root / 'app/app-build.json').write_text(json.dumps(
                {'version': '0.5.0-beta', 'commit': 'app123'}), encoding='utf-8')
            (root / 'app/engine.json').write_text(json.dumps(
                {'build': '25480438', 'commit': 'engine456'}), encoding='utf-8')
            (sdk / 'hellforge_mod.h').write_text('#define HF_MOD_SDK_VERSION 20\n', encoding='utf-8')
            content = sdk / 'hellforge_content.h'
            content.write_text('#define HF_ITEM_SHEAR_OTHER 1\n#define HF_ITEM_SHEAR 2\n', encoding='utf-8')
            result = search_api('HF_ITEM_SHEAR', install=root)
            self.assertEqual(result['matches'][0]['match_line'], 2)
            self.assertEqual(result['environment']['sdk'], 20)
            self.assertEqual(result['environment']['app_commit'], 'app123')
            self.assertEqual(result['environment']['engine_commit'], 'engine456')
            content.write_text('#define HF_ITEM_REPLACEMENT 3\n', encoding='utf-8')
            self.assertEqual(search_api('HF_ITEM_SHEAR', install=root)['matches'], [])
            self.assertEqual(search_api('ITEM impossible', install=root)['matches'], [])
            with self.assertRaises(ValueError):
                search_api('!!!', install=root)

    def test_non_installation_is_rejected(self):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(ValueError):
                environment(folder)


if __name__ == '__main__':
    unittest.main()
