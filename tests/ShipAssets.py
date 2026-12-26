import json
from pathlib import Path
from xml.etree import ElementTree as ET

folder = Path('Mods/UltimateModMenuShipUpgrades')
root = folder / 'data/config/export/main/asset'
assert json.loads((folder / 'modinfo.json').read_text())['Version'] == '0.2.1'
items = ET.parse(root / 'assets.xml')
fleet = ET.parse(root / items.find('.//Include').get('File'))
menu = Path('ImGuiHook/Directories/Menu/Menu.cpp').read_text(encoding='latin1')
assets = items.findall('./ModOp/Asset') + fleet.findall('./ModOp/Asset')
by_id = {a.findtext('Values/Standard/GUID'): a.find('Values') for a in assets}
assert len(by_id) == len(assets) == 16
for n in range(12):
    guid = str(9900001+n)
    assert guid in menu
    item = by_id[guid]
    category = ['VehicleUpgrade/ForwardSpeedUpgrade', 'AttackableUpgrade/MaxHitpointsUpgrade',
                'AttackableUpgrade/SelfHealUpgrade'][n//4]
    assert int(item.findtext(category+'/Value')) == (n%4+1)*50
for key, value in [('9900211','1'), ('9900212','0')]:
    assert 'SetUnlockNet('+key+')' in menu
    values = by_id[key]
    assert values.findtext('.//UnlockNeeded') == key
    assert key in [n.text for n in values.findall('.//LockAssets/Item/Asset')]
    state_action = 'UnlockAssets' if value == '1' else 'LockAssets'
    assert values.findtext('.//'+state_action+'/Item/Asset') == '9900213'
    assert values.findtext('Locked/DefaultLockedState') == '1'
    assert values.find('.//NegateCondition') is None
    assert values.findtext('.//ActionBuff/AddBuff') == value
    assert values.findtext('.//ActionBuff/BuffAsset') == '9900200'
buff = by_id['9900200']
assert buff.findtext('ItemEffect/AllowStacking') == '0'
for tag in ['ForwardSpeedUpgrade','MaxHitpointsUpgrade','SelfHealUpgrade','BaseDamageUpgrade','LoadingSpeedUpgrade']:
    assert buff.findtext('.//'+tag+'/Value') == ('100' if tag=='LoadingSpeedUpgrade' else '50')
print('Ship asset references and configured bonuses passed')
