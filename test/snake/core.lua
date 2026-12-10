local M = dofile('core.lua')
local count = 0
local function test(name, fn)
    fn()
    count = count + 1
    print('OK ' .. name)
end
local function eq(a, b) assert(a == b, tostring(a) .. ' ~= ' .. tostring(b)) end
local function valid(g)
    local occupied = {}
    for _, p in ipairs(g.snake) do
        assert(p.x >= 0 and p.x < g.cols and p.y >= 0 and p.y < g.rows)
        local k = p.y * g.cols + p.x
        assert(not occupied[k], 'overlapping snake')
        occupied[k] = true
    end
    if g.food then
        assert(g.food.x >= 0 and g.food.x < g.cols and g.food.y >= 0 and g.food.y < g.rows)
        assert(not occupied[g.food.y * g.cols + g.food.x], 'food on snake')
    end
end

test('new state and bounded boards', function()
    for _, size in ipairs({{3,1},{4,2},{12,18},{32,32},{1,0},{99,99},{3.9,2.9}}) do
        local calls = 0
        local g = M.new(size[1], size[2], function(n)
            assert(n >= 1 and n <= 1024 and n == math.floor(n))
            calls = calls + 1
            return n
        end)
        eq(g.cols, math.max(3, math.min(32, math.floor(size[1]))))
        eq(g.rows, math.max(1, math.min(32, math.floor(size[2]))))
        eq(g.status, 'ready'); eq(g.direction, 'right'); eq(g.pending, 'right'); eq(g.score, 0)
        eq(g.snake[1].x, math.max(2, math.floor(g.cols / 2)))
        eq(g.snake[1].y, math.floor(g.rows * 0.62))
        assert(#g.snake >= 1 and #g.snake < g.cols * g.rows)
        valid(g); eq(calls, 1)
    end
    valid(M.new(12,18))
end)

test('invalid directions do not start or mutate game', function()
    local g = M.new(12,18)
    for _, dir in ipairs({'LEFT', '', 'diagonal', 1, false, {}}) do
        M.turn(g, dir)
        eq(g.status, 'ready'); eq(g.pending, 'right')
    end
    M.turn(g, nil); eq(g.status, 'ready')
end)

test('turn starts and admits only one queued change', function()
    local g = M.new(12,18)
    M.turn(g, 'up'); eq(g.status, 'running'); eq(g.pending, 'up')
    M.turn(g, 'left'); M.turn(g, 'down'); M.turn(g, 'right'); eq(g.pending, 'up')
    local h = M.new(12,18)
    M.turn(h, 'right'); M.turn(h, 'left'); eq(h.pending, 'right')
    M.turn(h, 'down'); eq(h.pending, 'down')
end)

test('first left safely reorients body on all board widths', function()
    for cols = 3, 32 do
        local g = M.new(cols,1)
        local length = #g.snake
        M.turn(g, 'left'); eq(g.pending, 'left'); eq(g.status, 'running')
        eq(#g.snake, length); valid(g)
        for i = 2, #g.snake do eq(g.snake[i].x, g.snake[1].x + i - 1) end
    end
end)

test('step moves running state and releases queued turn', function()
    local g = M.new(12,18)
    local x, y = g.snake[1].x, g.snake[1].y
    M.step(g); eq(g.snake[1].x, x); eq(g.snake[1].y,y)
    g.food = {x=0,y=0}
    M.turn(g,'up'); M.step(g)
    eq(g.direction,'up'); eq(g.snake[1].x,x); eq(g.snake[1].y,y-1); eq(#g.snake,3)
    M.turn(g,'down'); eq(g.pending,'up')
    M.turn(g,'left'); M.step(g); eq(g.snake[1].x,x-1); eq(g.direction,'left')
    valid(g)
end)

test('food grows and respawns at a free indexed cell', function()
    local bound
    local g = M.new(12,18,function(n) bound=n; return n end)
    local x, y = g.snake[1].x, g.snake[1].y
    g.food={x=x+1,y=y}; M.turn(g,'right'); M.step(g)
    eq(g.score,1); eq(#g.snake,4); eq(bound,212)
    eq(g.food.x,11); eq(g.food.y,17); valid(g)
end)

test('wall collision stops without moving', function()
    local g = M.new(3,2)
    local x = g.snake[1].x
    M.turn(g,'right'); M.step(g); eq(g.status,'over'); eq(g.snake[1].x,x)
    M.turn(g,'up'); M.step(g); eq(g.status,'over'); eq(g.snake[1].x,x)
end)

test('body collision stops but vacating tail is legal', function()
    local function shaped()
        local g=M.new(4,4)
        g.status='running'; g.direction='up'; g.pending='left'
        g.snake={{x=1,y=1},{x=1,y=2},{x=0,y=2},{x=0,y=1}}
        g.food={x=3,y=3}
        return g
    end
    local g=shaped(); M.step(g); eq(g.status,'running'); eq(g.snake[1].x,0); valid(g)
    g=shaped(); g.snake[5]={x=0,y=0}; M.step(g); eq(g.status,'over')
end)

test('full board wins without requesting random zero', function()
    local g=M.new(3,1,function(n) assert(n>0); return 1 end)
    M.turn(g,'left'); M.step(g)
    eq(g.status,'won'); eq(g.score,1); eq(#g.snake,3); eq(g.food,nil); valid(g)
    M.turn(g,'right'); M.step(g); eq(g.status,'won')
end)

test('pause toggles and valid directions resume without reversal', function()
    local g=M.new(12,18)
    M.pause(g); eq(g.status,'ready')
    M.turn(g,'up'); M.pause(g); eq(g.status,'paused')
    local x,y=g.snake[1].x,g.snake[1].y
    M.step(g); eq(g.snake[1].x,x); eq(g.snake[1].y,y)
    M.turn(g,'bogus'); eq(g.status,'paused')
    M.turn(g,'left'); eq(g.status,'running'); eq(g.pending,'up')
    M.step(g); eq(g.direction,'up')
    M.pause(g); M.turn(g,'down'); eq(g.status,'running'); eq(g.pending,'up')
    M.pause(g); M.pause(g); eq(g.status,'running')
    g.status='over'; M.pause(g); eq(g.status,'over')
    g.status='won'; M.pause(g); eq(g.status,'won')
end)

test('e-ink interval starts conservative and speeds up with a floor', function()
    local g=M.new(12,18)
    eq(M.interval(g),350)
    local previous=350
    for score=1,1024 do
        g.score=score
        local tick=M.interval(g)
        assert(tick>=220 and tick<=previous and tick==math.floor(tick))
        if score==1 then assert(tick<350) end
        previous=tick
    end
    eq(previous,220)
end)

test('left start consumes the first queued change', function()
    local g=M.new(12,18)
    M.turn(g,'left'); M.turn(g,'up'); eq(g.pending,'left')
    g.food={x=0,y=0}; M.step(g); eq(g.direction,'left')
    M.turn(g,'up'); eq(g.pending,'up')
end)

test('all bounded dimensions yield valid fresh and left-start states', function()
    for cols=3,32 do
        for rows=1,32 do
            local g=M.new(cols,rows,function(n) return n end)
            valid(g); M.turn(g,'left'); valid(g)
        end
    end
end)

print('PASS snake core ' .. count .. ' tests')
