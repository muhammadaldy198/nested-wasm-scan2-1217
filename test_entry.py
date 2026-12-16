import os, subprocess, tempfile, unittest

class TestEntry(unittest.TestCase):
    def run_entry(self, text):
        with tempfile.TemporaryDirectory() as d:
            i, o = os.path.join(d, 'in'), os.path.join(d, 'out')
            os.mkdir(i); os.mkdir(o)
            open(os.path.join(i, 'x.in'), 'w').write(text)
            env = {**os.environ, 'MAKEFUN_INPUT_DIR': i,
                   'MAKEFUN_OUTPUT_DIR': o}
            subprocess.run(['node', 'main.ts'],
                           cwd=os.path.dirname(__file__),
                           env=env, check=True)
            return open(os.path.join(o, 'x.out')).read()

    def test_brief(self):
        self.assertEqual(
            self.run_entry('[{"id":1,"user":{"name":"Ada","age":30}},'
                           '{"id":2,"active":true,'
                           '"user":{"name":"Bob, Jr."}}]'),
            'active,id,user.age,user.name\n,1,30,Ada\n'
            'true,2,,"Bob, Jr."\n')

    def test_edges(self):
        self.assertEqual(self.run_entry('[]'), '\n')
        self.assertEqual(self.run_entry('[{},{}]'), '\n\n\n')
        self.assertEqual(
            self.run_entry('[{"a.b":1},{"a":{"b":2},'
                           '"c":[1,"x\\"y"],"d":null}]'),
            'a.b,c,d\n1,,\n2,"[1,""x\\""y""]",\n')

if __name__ == '__main__':
    unittest.main()
