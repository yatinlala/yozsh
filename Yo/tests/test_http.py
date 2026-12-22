"""Exercise the actual libcurl transports against loopback only, with synthetic keys."""
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from pathlib import Path
import subprocess
import tempfile
import threading
import unittest

ROOT = Path(__file__).resolve().parents[2]


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_POST(self):
        size = int(self.headers.get('Content-Length', 0))
        body = json.loads(self.rfile.read(size)) if size else None
        self.server.requests.append((self.path, self.headers, body))
        reply = self.server.responses.pop(0) if self.server.responses else {}
        data = json.dumps(reply).encode()
        self.send_response(200)
        self.send_header('Content-Length', str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    do_GET = do_POST


def chat_call(name, **args):
    call = dict(id='tc1',type='function',function=dict(name=name,arguments=json.dumps(args)))
    return dict(choices=[dict(finish_reason='tool_calls',message=dict(tool_calls=[call]))])


def text(s):
    return dict(choices=[dict(finish_reason='stop',message=dict(content=s))])


def anthropic(name, **args):
    return dict(stop_reason='tool_use',content=[dict(type='tool_use',name=name,input=args,id='t')])


class HTTP(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.home = Path(self.tmp.name)
        self.server = HTTPServer(('127.0.0.1',0),Handler)
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.requests = self.server.requests = []
        self.server.responses = []
        threading.Thread(target=self.server.serve_forever,args=(.02,),daemon=True).start()

    def shell(self, script, *responses, check=True):
        self.server.responses = list(responses)
        url = f'http://127.0.0.1:{self.server.server_port}/v1'
        env = dict(HOME=str(self.home),PATH=f'{self.home}:/usr/bin:/bin',NO_PROXY='*')
        for provider in ('ANTHROPIC','OPENAI','OPENROUTER','LLAMA','COMPATIBLE'):
            env[f'YOZSH_{provider}_URL'] = url
        result = subprocess.run([ROOT/'Src/zsh','-dfc',script],env=env,cwd=self.home,
                                capture_output=True,text=True,timeout=8)
        if check:
            self.assertEqual(result.returncode,0,result.stderr)
            self.assertEqual(self.server.responses,[])
            return [json.loads(s) for s in result.stdout.splitlines()]
        return result

    def test_anthropic_key_precedence_docs(self):
        result = self.shell('''
        keyfn() { print dummy; print ignored; }
        YOZSH_ANTHROPIC_API_KEY_CMD=keyfn
        yo --backend=anthropic -m demo -- -help
        ANTHROPIC_API_KEY=other
        yo question
        ''',anthropic('shell_docs'),anthropic('chat',text='ok'),anthropic('command',command='date',explanation='time'))
        self.assertEqual(result[1],dict(kind='command',text='date',explanation='time'))
        self.assertEqual(self.requests[0][0],'/v1/messages')
        self.assertEqual(self.requests[0][1]['x-api-key'],'dummy')
        self.assertEqual(self.requests[2][1]['x-api-key'],'other')
        body = self.requests[0][2]
        self.assertEqual(body['model'],'demo')
        self.assertNotIn('temperature',body)
        self.assertEqual(body['thinking'],dict(type='disabled'))
        self.assertEqual(body['max_tokens'],512)
        self.assertIn('web_search',[t['name'] for t in self.requests[0][2]['tools']])
        self.assertIn('YOZSH_',self.requests[1][2]['messages'][-1]['content'][0]['content'])

    def test_openai_response_and_replay(self):
        def response(name, **args):
            return dict(status='completed',error=None,output=[dict(type='reasoning',id='r'),
                dict(type='function_call',name=name,call_id='a',arguments=json.dumps(args))])
        result = self.shell('OPENAI_API_KEY=demo; yo -b openai question',
                            response('shell_docs'),response('chat',text='doc'))
        self.assertEqual(result[0]['text'],'doc')
        path, headers, body = self.requests[-1]
        self.assertEqual(path,'/v1/responses')
        self.assertEqual(headers['Authorization'],'Bearer demo')
        self.assertEqual(body['input'][-3]['type'],'reasoning')
        self.assertEqual(body['input'][-1]['type'],'function_call_output')

    def test_router_and_discovery(self):
        self.shell('''
        OPENROUTER_API_KEY=dummy
        YOZSH_OPENROUTER_PROVIDER=deepinfra
        yo -b openrouter hi
        yo -b local yo
        ''',chat_call('chat',text='ok'),dict(data=[dict(id='only-model')]),text('ok'))
        self.assertEqual(self.requests[0][2]['provider']['only'],['deepinfra'])
        self.assertEqual(self.requests[1][0],'/v1/models')
        self.assertEqual(self.requests[2][0],'/v1/chat/completions')
        self.assertEqual(self.requests[2][2]['model'],'only-model')
        self.assertEqual(len(self.requests[2][2]['messages']),2)

    def test_local_alias_and_prompt(self):
        (self.home/'model.gguf').touch()
        router = self.home/'router'/'alias'
        router.mkdir(parents=True)
        (router/'model.gguf').symlink_to(self.home/'model.gguf')
        self.shell('''LLMS=$HOME YOZSH_LLAMA_MODEL=$HOME/model.gguf
        YOZSH_LLAMA_SYSTEM_PROMPT='prefer zsh builtins'
        yo -b local hi''',text('ok'))
        self.assertEqual(self.requests[0][2]['model'],'alias')
        self.assertIn('prefer zsh builtins',self.requests[0][2]['messages'][0]['content'])

    def test_compaction(self):
        self.shell('''
        YOZSH_BACKEND=compatible YOZSH_COMPATIBLE_MODEL=demo
        YOZSH_CONTEXT_WINDOW=256
        yo first
        yo second
        ''',text('past '*100),text('summary'),text('ok'))
        self.assertNotIn('tools',self.requests[1][2])
        self.assertEqual(self.requests[2][2]['messages'][2]['content'],'summary')

    def test_search_and_man(self):
        for cmd in ['ddgs','man']:
            f = self.home/cmd
            f.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
            f.chmod(0o700)
        self.shell('yo -b llama -m demo question',chat_call('web_search',query='$(touch bad)'),
                   chat_call('lookup_help',command='ls',topic='ls'),text('ok'))
        self.assertIn('$(touch bad)',self.requests[1][2]['messages'][-1]['content'])
        self.assertIn('ls',self.requests[2][2]['messages'][-1]['content'])
        self.assertFalse((self.home/'bad').exists())

    def test_disabled_and_malformed(self):
        result = self.shell('YOZSH_DISABLE_TOOLS=(lookup_help web_search); yo -b llama -m m x',
                            chat_call('lookup_help',command='ls',topic='ls'),check=False)
        self.assertNotEqual(result.returncode,0)
        self.assertNotIn('lookup_help',[t['function']['name'] for t in self.requests[0][2]['tools']])
        result = self.shell('yo -b llama -m demo hi',chat_call('command',command='bad'),check=False)
        self.assertNotEqual(result.returncode,0)
        self.assertEqual(result.stdout,'')


if __name__ == '__main__':
    unittest.main()
