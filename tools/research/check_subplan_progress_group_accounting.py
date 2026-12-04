"""Check progress group transfers and ratio accounting with synthetic ledgers."""
import importlib.util
from pathlib import Path

spec = importlib.util.spec_from_file_location(
    'progress', Path(__file__).with_name('report_subplan_progress.py'))
progress = importlib.util.module_from_spec(spec)
spec.loader.exec_module(progress)


def row(identifier, status, group):
    value = {'id': identifier, 'parent': 'p', 'status': status, 'progressGroup': group}
    value.update({'evidence': ['receipt']} if status == 'complete' else {'readiness': 'ready'})
    return value


def ledger(rows):
    return {'schema': 'libdxfrw-subplan-slice-progress-v1',
            'plans': {'codec': rows, 'consumer_3d_qualification': [],
                      'refactoring_api': []}}


def checked(before, after):
    result = progress.summarize(after, before)
    plans = [result[name] for name in progress.NAMES]
    for item in plans + list(result['progressGroups'].values()):
        if item['percentagePointDeltaExact'] is not None:
            components = (item['earnedProgressRateExactPercentage'] +
                          item['scopeEffectExactPercentagePoints'] +
                          item['retiredCompletionEffectExactPercentagePoints'] +
                          item['membershipEffectExactPercentagePoints'])
            assert abs(item['percentagePointDeltaExact'] - components) < 0.00001
    return result


before = ledger([row('x', 'complete', 'A'), row('y', 'open', 'A'), row('z', 'open', 'B')])
after = ledger([row('x', 'complete', 'B'), row('y', 'open', 'A'), row('z', 'open', 'B')])
result = checked(before, after)
groups = result['progressGroups']
assert groups['A']['membershipExited'] == ['x'] and groups['B']['membershipEntered'] == ['x']
for group in groups.values():
    assert not group['closed'] and not group['reopened'] and not group['retiredCompleted']
    assert group['earnedCompletedDelta'] == 0
assert groups['A']['membershipEffectExactPercentagePoints'] == -100
assert groups['B']['membershipEffectExactPercentagePoints'] == 50
rendered = progress.render_markdown({'revision': 'a' * 40, 'comparison': 'b' * 40,
                                     'commitKind': 'non-source', 'sourcePaths': [],
                                     'plans': result, 'speed': None})
assert 'membershipExited: `x`' in rendered and 'membershipEntered: `x`' in rendered
assert 'membership effect -100.000000 pp; scope effect +50.000000 pp' in rendered
assert 'membership effect +50.000000 pp; scope effect +0.000000 pp' in rendered
assert 'closed: `x`' not in rendered and 'retiredCompleted: `x`' not in rendered

before_open = ledger([row('x', 'open', 'A'), row('y', 'open', 'A'), row('z', 'open', 'B')])
closed = ledger([row('x', 'complete', 'B'), row('y', 'open', 'A'), row('z', 'open', 'B')])
groups = checked(before_open, closed)['progressGroups']
assert groups['A']['membershipExited'] == ['x'] and not groups['A']['closed']
assert groups['A']['earnedCompletedDelta'] == 0
assert groups['B']['membershipEntered'] == ['x'] and groups['B']['closed'] == ['x']
assert groups['B']['earnedCompletedDelta'] == 1 and groups['B']['membershipCompletedDelta'] == 0

reopened = ledger([row('x', 'open', 'B'), row('y', 'open', 'A'), row('z', 'open', 'B')])
groups = checked(before, reopened)['progressGroups']
assert groups['A']['reopened'] == ['x'] and groups['A']['membershipExited'] == ['x']
assert groups['A']['earnedCompletedDelta'] == -1
assert groups['B']['membershipEntered'] == ['x'] and not groups['B']['closed']
assert groups['B']['earnedCompletedDelta'] == 0

moved = ledger([row('y', 'open', 'A'), row('z', 'open', 'B')])
moved['plans']['refactoring_api'].append(row('x', 'complete', 'B'))
try:
    progress.summarize(moved, before)
except ValueError as error:
    assert 'slice moved between plans' in str(error) and 'x' in str(error)
else:
    raise AssertionError('cross-plan move was accepted')


def require_error(current, previous, expected):
    try:
        progress.summarize(current, previous)
    except ValueError as error:
        assert expected in str(error), str(error)
    else:
        raise AssertionError(f'expected rejection containing {expected!r}')


missing = ledger([row('y', 'open', 'A'), row('z', 'open', 'B')])
require_error(missing, before, 'prior slice IDs removed from ledger')

retired_x = {'id': 'x', 'parent': 'p', 'status': 'retired',
             'progressGroup': 'A', 'supersededBy': ['y']}
retirement = ledger([retired_x, row('y', 'open', 'A'), row('z', 'open', 'B')])
retirement_report = checked(before, retirement)
assert retirement_report['codec']['retiredCompleted'] == ['x']
assert retirement_report['progressGroups']['A']['retiredCompleted'] == ['x']
assert retirement_report['codec']['previousRemaining'] == retirement_report['codec']['remaining'] == 2
for item in (retirement_report['codec'], retirement_report['progressGroups']['A']):
    assert item['earnedCompletedDelta'] == item['earnedProgressRateExactPercentage'] == 0
    assert item['completedDelta'] == -1
assert retirement_report['codec']['retiredCompletionEffectExactPercentagePoints'] == -50.0
assert retirement_report['codec']['scopeEffectExactPercentagePoints'] == 16.666667

# Replacing a completed outcome and closing the replacement in the same
# commit earns a closure even though the completed count stays level.
replacement_closed = ledger([retired_x, row('y', 'complete', 'A'), row('z', 'open', 'B')])
item = checked(before, replacement_closed)['codec']
assert item['completedDelta'] == 0 and item['earnedCompletedDelta'] == 1
assert item['earnedProgressRateExactPercentage'] == 50.0
assert item['retiredCompletionEffectExactPercentagePoints'] == -50.0

item = checked(before, reopened)['codec']
assert item['earnedCompletedDelta'] == -1 and item['reopened'] == ['x']
assert item['retiredCompletionEffectExactPercentagePoints'] == 0.0
require_error(missing, retirement, 'prior slice IDs removed from ledger')
require_error(before, retirement, 'retired slice reactivated')

changed_replacements = dict(retired_x, supersededBy=['z'])
require_error(ledger([changed_replacements, row('y', 'open', 'A'),
                      row('z', 'open', 'B')]), retirement,
              'retired slice replacement history changed')

cross_plan_retired = ledger([row('y', 'open', 'A'), row('z', 'open', 'B')])
cross_plan_retired['plans']['refactoring_api'] = [
    dict(retired_x, supersededBy=['w']), row('w', 'open', 'A')]
require_error(cross_plan_retired, retirement, 'slice moved between plans')

retired_y = {'id': 'y', 'parent': 'p', 'status': 'retired',
             'progressGroup': 'A', 'supersededBy': ['z']}
transitive = ledger([retired_x, retired_y, row('z', 'open', 'B')])
transitive_report = progress.summarize(transitive, retirement)
assert transitive_report['codec']['retired'] == ['y']

self_replacement = dict(retired_x, supersededBy=['x'])
require_error(ledger([self_replacement, row('y', 'open', 'A'),
                      row('z', 'open', 'B')]), retirement,
              'cyclic retired slice replacement lineage')

cycle = ledger([retired_x, dict(retired_y, supersededBy=['x']),
                row('z', 'open', 'B')])
require_error(cycle, retirement, 'cyclic retired slice replacement lineage')

duplicate = dict(retired_x, supersededBy=['y', 'y'])
require_error(ledger([duplicate, row('y', 'open', 'A'),
                      row('z', 'open', 'B')]), retirement,
              'retired slice has invalid replacements')

zero_previous = progress.completion_metrics(1, 1, 0, 0)
assert zero_previous['percentagePointDeltaExact'] is None
assert zero_previous['scopeEffectExactPercentagePoints'] is None
assert zero_previous['earnedProgressRateExactPercentage'] == 100.0
print('PASS: group transfers, retirement history, cross-plan rejection, and zero-denominator handling')
