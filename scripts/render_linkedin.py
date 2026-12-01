#!/usr/bin/env python3
"""Keep the plain-text and HTML versions of the editorial Markdown in sync."""
from pathlib import Path
import re,html,base64,mimetypes
root=Path(__file__).resolve().parents[1]/'linkedin'
source=(root/'articolo-linkedin.md').read_text()
def inline(text):
 text=html.escape(text)
 text=re.sub(r'\[([^\]]+)\]\(([^)]+)\)',r'<a href="\2">\1</a>',text)
 text=re.sub(r'\*\*([^*]+)\*\*',r'<strong>\1</strong>',text)
 text=re.sub(r'\*([^*]+)\*',r'<em>\1</em>',text)
 return text
chunks=[];plain=[]
for block in source.strip().split('\n\n'):
 if block.startswith('!['):
  match=re.fullmatch(r'!\[([^\]]+)\]\(([^)]+)\)\n\*(.+)\*',block,re.S)
  if not match:raise ValueError('Malformed figure')
  alt,url,caption=match.groups();assert (root/url).exists(),url
  chunks.append(f'<figure><img src="{html.escape(url)}" alt="{html.escape(alt)}"><figcaption>{inline(caption)}</figcaption></figure>')
  plain.append('[Inserire immagine: '+url+']\n'+caption)
 else:
  heading=re.match(r'^(#{1,2}) (.*)$',block,re.S)
  if heading:tag='h'+str(len(heading[1]));text=heading[2]
  else:tag='p';text=block
  chunks.append(f'<{tag}>{inline(text)}</{tag}>')
  text=re.sub(r'\[([^\]]+)\]\(([^)]+)\)',r'\1 (\2)',text)
  text=re.sub(r'\*\*([^*]+)\*\*',r'\1',text)
  plain.append(text.strip('*'))
title=source.splitlines()[0][2:]
css='''body{margin:0;background:#f4f1e9;color:#233043;font:19px/1.75 Georgia,serif}main{max-width:860px;margin:auto;padding:42px 28px 90px}.cover{width:100%;display:block;border-radius:12px}h1{font:700 43px/1.12 Arial,sans-serif;letter-spacing:-1.3px;margin:40px 0 30px}h2{font:700 27px/1.2 Arial,sans-serif;margin:43px 0 20px}p{margin:0 0 22px}figure{margin:36px 0;text-align:center}figure img{max-width:100%;height:auto}figure img[data-source*="00-dispositivo"]{width:520px}figure img[data-source*="04-cin"]{width:360px;image-rendering:pixelated}figure img[data-source*="08-partita"]{width:430px}figcaption{font:14px/1.6 Arial,sans-serif;color:#67727a;margin:10px 0}.meta{font:13px Arial,sans-serif;letter-spacing:2px;color:#227578;margin:0 0 20px}a{color:#227578}'''
page=f'<!doctype html><html lang="it"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>{html.escape(title)}</title><style>{css}</style></head><body><main><div class="meta">GIUSEPPE LUPO · ESPERIMENTI CON L’AI / 10</div><img src="copertina.png" class="cover" alt="Tamagotchi fatto in casa">'+''.join(chunks)+'</main></body></html>'
# Make the preview self-contained, like the Mac/Windows LinkedIn article.
# Copying rendered HTML can then carry image bytes instead of local file paths.
def embed_image(match):
 relative=html.unescape(match.group(1))
 path=(root/relative).resolve()
 if not path.is_relative_to(root.resolve()):raise ValueError('Image outside editorial folder')
 mime=mimetypes.guess_type(path.name)[0]
 if mime not in ('image/png','image/jpeg','image/gif','image/webp'):raise ValueError('Unsupported image')
 data=base64.b64encode(path.read_bytes()).decode('ascii')
 return f'<img data-source="{html.escape(relative,quote=True)}" src="data:{mime};base64,{data}"'
page=re.sub(r'<img src="([^"]+)"',embed_image,page)
(root/'anteprima-articolo.html').write_text(page)
(root/'articolo-da-incollare.txt').write_text('\n\n'.join(plain)+'\n')
print('Article and plain text synchronized; self-contained HTML with embedded images generated.')
