"""Simulate local navigation with no console, no downloads and an empty catalog directory."""
import sys, subprocess, tempfile, pathlib, urllib.request, urllib.error
from playwright.sync_api import sync_playwright
with tempfile.TemporaryDirectory() as d:
    pathlib.Path(d,'mnt').mkdir()
    server=subprocess.Popen([sys.argv[1]],cwd=d,stdout=subprocess.PIPE,text=True)
    try:
        url=server.stdout.readline().strip()
        assert url.startswith('http://127.0.0.1:')
        for path,headers in [('key/256',{}),('key/0',{'Origin':'https://example.org','X-HKL-Menu':'1'})]:
            try:
                urllib.request.urlopen(urllib.request.Request(url+path,data=b'',headers=headers),timeout=4)
                raise AssertionError('unexpected acceptance')
            except urllib.error.HTTPError as e: assert e.code==403
        with sync_playwright() as pw:
            browser=pw.chromium.launch(channel='chrome')
            p=browser.new_page(viewport={'width':1920,'height':1080})
            p.set_default_timeout(7000)
            p.on('pageerror',lambda e: print(e))
            p.goto(url)
            p.wait_for_selector('.current:has-text("EmuStore")')
            p.screenshot(path='/tmp/stores-page2.png')
            p.close()
            p=browser.new_page(viewport={'width':1920,'height':1080})
            p.set_default_timeout(7000)
            p.goto(url)
            p.wait_for_selector('.current:has-text("EmuStore")')
            assert p.locator('link[rel=icon]').get_attribute('href').startswith('data:image/png;base64,')
            p.keyboard.press('ArrowUp')
            p.wait_for_selector('.current:has-text("Overdrive")')
            p.keyboard.press('ArrowUp')
            p.wait_for_selector('.current:has-text("Pegasus")')
            p.screenshot(path='/tmp/stores-page1.png')
            p.keyboard.press('ArrowDown')
            p.wait_for_selector('.current:has-text("Overdrive")')
            p.keyboard.press('ArrowDown')
            p.wait_for_selector('.current:has-text("EmuStore")')
            p.keyboard.press('Enter')
            p.wait_for_selector('#overlay:not([hidden])')
            assert 'EmuStore' in p.inner_text('#question')
            p.keyboard.press('Escape')
            p.wait_for_selector('#overlay[hidden]',state='attached')
            p.click('[data-k="4096"]')
            p.wait_for_selector('.list')
            p.click('[data-k="32768"]')
            p.wait_for_selector('.marked')
            p.click('[data-k="8192"]')
            p.wait_for_selector('text=Stores cerrado')
            browser.close()
        assert server.wait(timeout=4)==0
        assert list(pathlib.Path(d).iterdir())==[pathlib.Path(d,'mnt')]
        print('PASS local browser, origin, controller keys, grid, list, selection, cancel and exit')
    finally:
        if server.poll() is None: server.terminate();server.wait()
