"""Interactive tests use a real terminal but only a synthetic Codex executable."""
import fcntl
import json
import os
from pathlib import Path
import pty
import select
import signal
import struct
import tempfile
import termios
import time
import unittest

ROOT = Path(__file__).resolve().parents[2]
SHELL = ROOT / 'Src/zsh'
MOCK = '''#!/usr/bin/env python3
import json, sys, time, os
data = sys.stdin.read()
dialogue = json.loads(data.split('Dialogue: ',1)[1])
with open(os.environ['HOME']+'/requests','a') as f:
    print(json.dumps(dialogue),file=f)
last = dialogue[-1]
if last['role']=='tool':
    name, args = 'chat', {'text':'READ-OK'}
elif data.startswith('Summarize'):
    name, args = 'chat', {'text':'SUMMARIZED'}
else:
    query = json.loads(last['content'])['request']
    name, args = 'chat', {'text':'ANSWERED'}
    if query.startswith('[continuation]'):
        args['text']='CONTINUED'
    elif query.startswith("what's"):
        name,args = 'command',dict(command='print RESULT',explanation='REVIEW',pending=True)
    elif query=='screen':
        name,args = 'scrollback',dict(lines=50)
    elif query=='bad':
        name,args = 'command',dict(command='echo one\\ntouch invalid',explanation='unsafe')
    elif query=='wait':
        print('waiting',file=open(os.environ['HOME']+'/waiting','w'))
        time.sleep(20)
print(json.dumps(dict(name=name,arguments=json.dumps(args))))
'''


class Editor(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.home = Path(self.tmp.name)
        (self.home / 'codex').write_text(MOCK)
        (self.home / 'codex').chmod(0o700)
        (self.home / '.zshrc').write_text('''
module_path=( "$ROOT/Yo/tests/Modules" "$ROOT/Test/Modules" )
PS1='READY> '
YOZSH_BACKEND=codex
YOZSH_DISABLE_TOOLS=(web_search)
bindkey -e
''')
        self.pid, self.fd = pty.fork()
        if not self.pid:
            os.chdir(self.home)
            os.execve(SHELL, ['zsh', '-di'], dict(PATH=f'{self.home}:/usr/bin:/bin',
                      HOME=str(self.home), ROOT=str(ROOT), TERM='xterm', LANG='C.UTF-8'))
        self.output = b''
        self.addCleanup(self.cleanup)
        self.expect(b'READY>')

    def cleanup(self):
        os.close(self.fd)
        if self.pid:
            for _ in range(100):
                if os.waitpid(self.pid, os.WNOHANG)[0]:
                    break
                time.sleep(.01)
            else:
                os.kill(self.pid, signal.SIGKILL)
                os.waitpid(self.pid, 0)
        self.tmp.cleanup()

    def send(self, data):
        os.write(self.fd, data)

    def expect(self, marker):
        deadline = time.monotonic()+5
        while marker not in self.output:
            if not select.select([self.fd], [], [], max(0, deadline-time.monotonic()))[0]:
                self.fail(f'missing {marker!r}: {self.output!r}')
            self.output += os.read(self.fd, 8192)
        self.output = self.output.split(marker, 1)[1]

    def requests(self):
        return list(map(json.loads, (self.home / 'requests').read_text().splitlines()))

    def test_literal_review_edit_continue(self):
        self.send(b"yo -b codex --model=fake what's $(touch injected); *?\r")
        self.expect(b'REVIEW  [awaiting result]')
        self.expect(b'print RESULT')
        self.assertFalse((self.home / 'injected').exists())
        self.assertEqual(len(self.requests()), 1)
        self.send(b'EDIT; false\r')
        self.expect(b'CONTINUED')
        first, second = self.requests()
        self.assertEqual(json.loads(first[-1]['content'])['request'], "what's $(touch injected); *?")
        cont = json.loads(second[-1]['content'])
        self.assertIn('Ran: print RESULTEDIT; false', cont['request'])
        self.assertIn('Exit status: 1', cont['request'])
        # A whole line: the echoed command alone must not satisfy this.
        self.assertIn('RESULTEDIT', cont['terminal_output'].splitlines())

    def test_wrapped_config_leaves_empty_prompt(self):
        fcntl.ioctl(self.fd, termios.TIOCSWINSZ, struct.pack('HHHH', 30, 42, 0, 0))
        self.send(b'yo --config\r')
        self.expect(b'backend=codex')
        self.expect(b'max_search_results=')
        self.expect(b'READY>')
        # Backspace after normal input must not reveal an old yo command.
        self.send(b'print okX\x7f > result\r')
        self.expect(b'READY>')
        self.assertEqual((self.home/'result').read_text(), 'ok\n')
        self.assertFalse((self.home/'requests').exists())

    def test_scrollback_reset_chat_and_history(self):
        self.send(b"print PREVIOUS-OUTPUT\r")
        self.expect(b'READY>')
        self.send(b'yo screen\r')
        self.expect(b'READ-OK')
        self.expect(b'READY>')
        self.send(b'\x10')
        self.expect(b'yo screen')
        first, second = self.requests()
        self.assertNotIn('PREVIOUS-OUTPUT', str(first))
        self.assertIn('PREVIOUS-OUTPUT', second[-1]['content'])
        self.send(b'\x15yo --reset\r')
        self.expect(b'cleared')
        self.expect(b'READY>')
        self.send(b'yo screen\r')
        self.expect(b'READ-OK')
        self.assertNotIn('PREVIOUS-OUTPUT', str(self.requests()[-1]))

    def test_completion_and_widget(self):
        (self.home / 'uniquefile').touch()
        self.send(b'yo read uniquef\t')
        self.expect(b'ile')
        self.send(b'\r')
        self.expect(b'ANSWERED')
        self.assertIn('uniquefile', self.requests()[0][0]['content'])
        self.expect(b'READY>')
        self.send(b'''mytab() { LBUFFER+=CUSTOM; }; zle -N mytab; bindkey '^I' mytab\r''')
        self.expect(b'READY>')
        self.send(b'yo read \t')
        self.expect(b'CUSTOM')
        self.send(b'\r')
        self.expect(b'ANSWERED')

    def test_rejection_and_cancel(self):
        self.send(b'yo bad\r')
        self.expect(b'invalid or empty reply')
        self.expect(b'yo bad')
        self.send(b'\x15yo wait\r')
        for _ in range(100):
            if (self.home / 'waiting').exists():
                break
            time.sleep(.02)
        self.assertTrue((self.home / 'waiting').exists())
        self.send(b'\x03')
        self.expect(b'cancelled')
        self.expect(b'yo wait')
        self.send(b'\x15print recovered\r')
        self.expect(b'READY>')
        self.assertFalse((self.home / 'invalid').exists())

    def test_vi_and_cancel_pending(self):
        self.send(b'bindkey -v\r')
        self.expect(b'READY>')
        self.send(b"yo what's next\r")
        self.expect(b'print RESULT')
        self.send(b'\x03')
        self.expect(b'READY>')
        self.send(b'print ordinary\r')
        self.expect(b'READY>')
        self.send(b'yo chat\n')
        self.expect(b'ANSWERED')
        self.assertEqual(len(self.requests()), 2)

    def test_kill_line_does_not_send_unrelated_command(self):
        self.send(b"yo what's next\r")
        self.expect(b'print RESULT')
        self.send(b'\x15print unrelated\r')
        self.expect(b'READY>')
        self.send(b'yo question\r')
        self.expect(b'ANSWERED')
        self.assertEqual(len(self.requests()), 2)
        self.assertNotIn('unrelated', str(self.requests()))

    def test_resize_and_exit(self):
        fcntl.ioctl(self.fd,termios.TIOCSWINSZ,struct.pack('HHHH', 37, 99, 0, 0))
        self.send(b'stty size\r')
        self.expect(b'37 99')
        self.send(b'exit 7\r')
        _, status = os.waitpid(self.pid,0)
        self.pid = None
        self.assertEqual(os.waitstatus_to_exitcode(status),7)


if __name__ == '__main__':
    unittest.main()
