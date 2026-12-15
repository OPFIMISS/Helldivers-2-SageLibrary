import unittest
from playbook import select,CASES

class PlaybookTests(unittest.TestCase):
    def test_player_phrases(self):
        for phrase,want in [
            ('落地后手臂往上抬，拿着炮弹跳不起来',{'jump','carry'}),
            ('冰华有冰片但只踉跄没冻住',{'freeze'}),
            ('左下角弹量不同步',{'ammo'}),
            ('军械库有条目却看不到模型',{'preview'}),
            ('训练场支援武器目录只有原版，补给点不能补针',{'range-list','range-service','range-state'}),
            ('小弹药盒和重新补给搞反了，奇点外圈吸不动',{'supply','gravity'}),
            ('未收录的新需求',set())]:
            with self.subTest(phrase=phrase):
                self.assertEqual({x['id'] for x in select(phrase)},want)

    def test_no_fabricated_results(self):
        self.assertEqual(len(CASES),len({c['id'] for c in CASES}))
        self.assertFalse(select('跳包落地姿势')[0]['checks'])
        self.assertEqual(select('天穹炮塔抬头射击')[0]['id'],'tower')
        self.assertEqual(select('反物质词条注册')[0]['id'],'trait')
