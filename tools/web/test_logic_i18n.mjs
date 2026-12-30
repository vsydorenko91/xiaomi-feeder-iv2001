import assert from 'node:assert/strict';
import { describe, it } from 'node:test';

import { tr, pickLang, errorWords, formatNextFeedParts } from './logic.mjs';

describe('i18n', () => {
    it('picks the stored language, else the browser', () => {
        assert.equal(pickLang('fr', 'en-US'), 'fr');
        assert.equal(pickLang('', 'fr-FR'), 'fr');
        assert.equal(pickLang(undefined, 'de'), 'en');
    });
    it('translates labels, built strings and problem text', () => {
        assert.equal(tr('Home', 'en'), 'Home');
        assert.equal(tr('Home', 'fr'), 'Accueil');
        assert.equal(tr(formatNextFeedParts({ hour: 9, min: 0, g: 20, in_min: 15 }).headline, 'fr'), 'Prochain repas · dans 15 min');
        assert.equal(tr('Feed failed (stuck); Bowl missing at feed', 'fr'), 'Repas raté (bloqué) ; Gamelle absente au repas');
        assert.equal(tr('Connection lost (12 min)', 'fr'), 'Connexion perdue (12 min)');
        assert.equal(tr('Something new', 'fr'), 'Something new');
        assert.equal(tr(errorWords('no_meal_today'), 'fr'), 'plus de repas prévu aujourd’hui');
    });
});

import { FR, RU } from './logic.mjs';
it('supports Russian labels, browser locales, portions and problems', () => {
    assert.equal(pickLang('ru', 'fr'), 'ru');
    assert.equal(pickLang('en', 'ru-RU'), 'en');
    assert.equal(pickLang('', 'ru-RU'), 'ru');
    for (const key of Object.keys(FR)) assert.ok(RU[key], key);
    assert.equal(tr('Schedule', 'ru'), 'Расписание');
    assert.equal(tr('05:30 · 8g', 'ru'), '05:30 · 8 г');
    assert.equal(tr('Next feed · in 17 min', 'ru'), 'Следующее кормление через 17 мин');
    assert.equal(tr('Connection lost (12 min)', 'ru'), 'Связь потеряна (12 мин)');
    assert.equal(tr('21 portion(s)', 'ru'), '21 порция');
    assert.equal(tr('12 portion(s)', 'ru'), '12 порций');
    assert.equal(tr('2 portion(s)', 'ru'), '2 порции');
});
