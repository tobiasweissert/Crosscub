local load=dofile
function dofile(n)return load('apps/browser/'..n)end
local M=dofile('model.lua')
local d=assert(M.parse([[<!doctype html><html><head><title>Original title</title><style>.hide {display:none} article p {font-weight:bold} #hero {font-size:20px} </style></head><body><nav><a href="/bad">Menu clutter</a></nav><main><article><h1 id="hero">A &amp; B</h1><p>A useful UTF-8 article: café &#x2014; news. <a href="../next?q=1&amp;x=2#part">Follow this</a></p><p class="hide">secret hidden</p><script>if(a < b) {fake='danger';}</script><img src="/image?id=1" alt="A scene"><form action="/search" method="get"><input name="q" value="hello world"><input name="sort" value="new"><button>Search</button></form></article></main></body></html>]],'https://example.org/news/story'))
assert(d.title=='Original title')
local function text(doc)local a={};for _,b in ipairs(doc.blocks)do for _,r in ipairs(b.spans or {})do a[#a+1]=r.text end end;return table.concat(a,' ')end
assert(text(d):find('café — news.',1,true));assert(not text(d):find('danger'));assert(not text(d):find('secret'));assert(not text(d):find('Menu clutter'))
assert(d.links[1].url=='https://example.org/next?q=1&x=2#part')
assert(#d.images==1 and d.images[1].url=='https://example.org/image?id=1')
local simple=assert(M.parse('<nav><a href="/nav">Go</a></nav><p>Hi</p>','https://example.org/',{reader=false}));assert(text(simple):find('Go'))
local f=assert(M.parse('<rss><channel><title>Live feed</title><item><title>Fresh &amp; real</title><link>https://news.example.org/a</link><pubDate>Today</pubDate></item></channel></rss>','https://news.example.org/feed'));assert(f.links[1].url=='https://news.example.org/a' and text(f):find('Fresh & real',1,true))
local U=dofile('url.lua');assert(U.resolve('https://e.org/a/b','../c#x')=='https://e.org/c#x');assert(U.resolve('https://e.org/a/b','?q=hi')=='https://e.org/a/b?q=hi');assert(not U.resolve('https://e.org/','javascript:bad'));assert(not U.resolve('https://e.org/','https://127.0.0.1/'));assert(not U.resolve('https://e.org/','/%zz'))
assert(not M.parse('\255','https://example.org/'))
print('PASS tokenizer/reader/entities/links/feed/CSS production model')
local hidden=assert(M.parse('<style>p{display:none!important}</style><article><p style="display:block">Must hide</p><h1>Visible heading</h1></article>','https://example.org/'))
assert(not text(hidden):find('Must hide',1,true),'important declaration lost to normal inline style')
local wrappers=assert(M.parse(string.rep('<div></div>',700)..'<article><p>Useful text retained after many empty wrappers.</p></article>','https://example.org/'));assert(text(wrappers):find('Useful text',1,true))
local ordered='<head><style>p{display:block}</style><base href="https://example.org/base/"><link rel="stylesheet" href="theme.css"><style>.shown{font-weight:bold}</style></head><article><p class="hidden">Hidden text</p><p class="shown" id="tail">Final visible tail</p></article>'
local plan=assert(M.discover(ordered,'https://example.org/'))
local withPlan=assert(M.parse(ordered,'https://example.org/',{css='.hidden{display:none}',discovery=plan}))
local withoutPlan=assert(M.parse(ordered,'https://example.org/',{css='.hidden{display:none}'}))
assert(#withPlan.blocks==#withoutPlan.blocks and #withPlan.blocks==1 and withPlan.blocks[1].spans[1].text=='Final visible tail')
assert(withPlan.stylesheets[1]=='https://example.org/base/theme.css'and withPlan.anchors.tail.b==withoutPlan.anchors.tail.b)
print('PASS reused stylesheet/base plan preserves CSS visibility/order and final anchors')
-- Direct: empty spacer cells must not generate separators or link targets.
local lazy=assert(M.parse('<article><a href="/home"><img src="/logo.GIF" alt="Home"></a><img src=""/><img data-original="/hero.png" src="data:placeholder"><img src="/track.png" width="1"></article>'))
assert(#lazy.images==1 and lazy.images[1].url=='https://example.org/hero.png' and lazy.links[1].label=='Home')
local row=assert(M.parse('<table><tr><td></td><th>A</th><td> </td><td><a href="/b">B</a></td><td></td></tr></table>'))
local cells={};for _,r in ipairs(row.blocks[1].spans)do cells[#cells+1]=r.text end
assert(table.concat(cells)=='A | B' and row.links[1].label=='B',table.concat(cells))
assert(M.decode('&trade; &equiv; &reg; &unknown;')=='™ ≡ ® &unknown;')
local latin='<HEAD><META HTTP-EQUIV="content-type" CONTENT="text/html; charset=iso-8859-1"></HEAD><p>Caf'..string.char(233)..'</p>'
local Source=dofile('source.lua')
for _,raw in ipairs({latin,Source.new(#latin,function(o,n)return latin:sub(o+1,o+n)end)})do
 assert(text(assert(M.parse(raw))):find('Café',1,true))
end
assert(not M.parse('<p>bad'..string.char(233)..'</p>') and not M.parse(latin..'\0'))
assert(text(assert(M.parse('<style>p.x.y#foo{display:none}</style><p id="foo" class="x y">secret</p><p class="x">public</p>')))=='public')
