"""Run with Python and the path to a 64-bit Lua 5.3 shared library."""
import ctypes as c
import re
import sys
from pathlib import Path

lua = c.CDLL(str(Path(sys.argv[1]).resolve()))
ptr, num = c.c_void_p, c.c_int
lua.luaL_newstate.restype = ptr
lua.luaL_openlibs.argtypes = [ptr]
lua.luaL_loadstring.argtypes = [ptr, c.c_char_p]
lua.lua_pcallk.argtypes = [ptr, num, num, num, c.c_ssize_t, ptr]
lua.lua_tolstring.argtypes = [ptr, num, ptr]
lua.lua_tolstring.restype = c.c_char_p
lua.lua_close.argtypes = [ptr]
source = Path('ImGuiHook/Directories/Menu/Menu.cpp').read_text(encoding='latin1')
pop, total, helpers, trade, counts, buffState, expedition = re.findall(r'R"lua\((.*?)\)lua"', source, re.S)

def execute(script):
    state = lua.luaL_newstate()
    try:
        lua.luaL_openlibs(state)
        code = lua.luaL_loadstring(state, script.encode()) or lua.lua_pcallk(state, 0, 1, 0, 0, None)
        message = lua.lua_tolstring(state, -1, None).decode()
        assert not code, message
        return message
    finally:
        lua.lua_close(state)

assert 'TOTAL|450\n' in execute('ts={AreaManager={AreaPopulation={PopulationCount=450}}}\n'+pop)
assert 'TOTAL|123\n' in execute('ts={Area={Current={Economy={PopulationCount=123}}}}\n'+pop)
assert 'Reported tiers only: 9' in execute('ts={AreaManager={AreaPopulation={GetPopulationCount=function() return 1 end}}}\n'+pop)
assert 'TOTAL|101\n' in execute('ts={Area={CurrentSelectedArea={IsOwnedByCurrentParticipant=true,Economy={PopulationCount=101}},Current={Economy={PopulationCount=12}}}}\n'+pop)
assert 'All islands: 67' in execute('ts={Economy={PopulationCount=67}}\n'+pop)
assert 'TOTAL|37' in execute('ts={Area={CurrentSelectedArea={IsOwnedByCurrentParticipant=true,Economy={PopulationCount=37}}}}\n'+total)
fleet = """
local ship={getName=function() return 'GameObject, oid 11' end}
local other={}
session={getObjectGroupByProperty=function() return {ship, other} end}
ts={Participants={GetCurrentParticipantID=0},Objects={GetObject=function(id)
    return {GetOwner=function() return 0 end,GetGUID=function() return 555 end,
    Attackable={SetDebugInvincible=function(value) assert(value) end}} end}}
"""
rows = execute(fleet+helpers+trade)
assert rows.count('SHIP|') == 2 and 'SHIP|555|' in rows and rows.endswith('DONE')
assert '2 ships, 2 trade vehicles' in execute(fleet+counts)
assert 'SHIP|555' in execute(fleet+"local f=session.getObjectGroupByProperty; session.getObjectGroupByProperty=function(id) if id==360 then return {} else return f() end end\n"+helpers+trade)
houses="""
local home={getName=function() return 'GameObject, oid 1' end}
local away={getName=function() return 'GameObject, oid 2' end}
session={getObjectGroupByProperty=function() return {[17]=home,[45]=away} end}
local residence={ResidentCount=12,ResidentMax=20,WorkforceOutput=8,GetHappiness=function() return 5 end,PopulationLevel={Guid=15000005}}
ts={Area={CurrentSelectedArea={ID=1,IsOwnedByCurrentParticipant=true,Economy={PopulationCount=12}}},
    Selection={Object={Residence=residence}},Objects={GetObject=function(id) return {Area={ID=id},Residence=residence} end}}
"""
assert 'RESIDENCE|12|20|8|5' in execute(houses+total)
assert 'TIER|15000005|12|' in execute(houses+pop)
sparse=fleet+"session.getObjectGroupByProperty=function() return {[17]=ship,[444]=other} end\n"
assert '2 ships, 2 trade vehicles' in execute(sparse+counts)
assert execute(sparse+helpers+trade).count('SHIP|')==2
fallback=fleet.replace('return 555','return 100438')+"session.getObjectGroupByProperty=function(p) if p==740 then return {ship} end return {} end\n"
assert 'SHIP|100438|' in execute(fallback+helpers+trade)
for flag, result in [('true','enabled'),('false','disabled')]:
    assert execute("ts={Unlock={GetIsUnlocked=function(id) assert(id==9900213) return "+flag+" end}}\n"+buffState)==result
assert 'ts.Area.Current.Economy.SetCheatItem(' in source
assert 'ts.Selection.Object.ItemContainer.SetCheatItemInSlot(' in source
assert 'ts.Selection.Object.ItemContainer.SetCheatItemInSocket(' in source
exp = """
local e={Guid=5, ExpeditionShipReturning=false}
e.SetCheatEndExpedition=function() e.ExpeditionShipReturning=true end
ts={Expedition={ExpeditionCount=1,Overview=e},Selection={Object={Expedition=e}}}
ts.Expedition.SetCheatEndExpeditions=function() ts.Expedition.ExpeditionCount=0 end
"""
for action in ['ship','overview','all','check']:
    result=execute(exp+"local action='"+action+"'\n"+expedition)
    if action=='check':
        assert result=='Expedition count: 1'
    else:
        assert result=='Sent 1'
        result=execute(exp+"local action='"+action+"'\nlocal poll=true\n"+("ts.Expedition.ExpeditionCount=0" if action=='all' else "e.ExpeditionShipReturning=true")+'\n'+expedition)
        assert result==('Count 0' if action=='all' else 'Returning'), result
diagnostics=Path('ImGuiHook/Directories/Menu/Diagnostics.h').read_text().split('inline Probe probes[] = {')[1].split('};')[0]
queries=re.findall(r'\{"[^"]+","([^"]+)"\}', diagnostics)
assert len(queries)==6
fixture=houses+"""
ts.Area.Current=ts.Area.CurrentSelectedArea
ts.Unlock={GetIsUnlocked=function() return false end}
ts.Expedition={ExpeditionCount=0}
"""
assert [execute(fixture+q) for q in queries]==['12','12','2','2','false','0']
print('Lua snapshots, actions and diagnostic reads passed')

warehouse = Path("ImGuiHook/Directories/Menu/IslandManager.h").read_text()
script = re.search(r'R"lua\((.*?)\)lua"', warehouse, re.S)[1]
fixture = """
local amounts={[1]=15,[2]=70,[3]=4}
local warehouse={
 GetStorageAmount=function(id) return amounts[id] end,
 GetStorageCapacity=function(id) if id==3 then error('unavailable') end return 60 end,
 AddAmount=function(id,delta) assert(id==1 and delta>0 and delta<=45); amounts[id]=amounts[id]+delta end
}
local island={ID=23,IsOwnedByCurrentParticipant=true,CityName='La Isla',Economy=warehouse}
session={getSessionGUID=function() return 101 end}
ts={Area={Current=island,CurrentSelectedArea=island}}
local goods={{1,true},{2,true},{3,true}}
local selected=false
local expected='101:23'
local target=40
"""
assert '1 40 60' in execute(fixture+script)
assert 'SUMMARY 1 1 0' in execute(fixture+"target=0 selected=true\n"+script)
assert '1 60 60' in execute(fixture+"target=999\n"+script)
assert 'SUMMARY 0 1 0' in execute(fixture+"target=10\n"+script)
assert 'SUMMARY 0 1 1' in execute(fixture+"warehouse.AddAmount=function() end\n"+script)
assert 'SUMMARY 0 2 0' in execute(fixture+"warehouse.AddAmount=function() error('denied') end\n"+script)
for invalid in ["expected='101:24'", "island.IsOwnedByCurrentParticipant=false","island.ID=nil"]:
    try:
        execute(fixture+invalid+"\n"+script)
    except AssertionError as err:
        assert 'Island changed' in str(err) or 'you own' in str(err), err
    else:
        raise AssertionError('unsafe target accepted')
print("Island stock and target guard tests passed")

fleet_source = Path("ImGuiHook/Directories/Menu/Fleet.h").read_text()
assert 'commands.enqueue(' in fleet_source
assert 'ts.Area.Current.Economy.SetCheatItem(' in fleet_source
print("Fleet equipment request checks passed")
