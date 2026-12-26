'use strict';

// 两端共用一套毛色。沿用虎斑猫骨架，把面部细节与浅色毛发分开。
CatRig.COATS.silver = {
    ...CatRig.COATS.orange,
    label: 'Silver tabby',
    fur: '#A7B6CB',
    stripe: '#657A99',
    rim: '#455574',
    eye: '#BCF7E0',
    lid: '#25384B',
    pupil: '#112435',
    mouth: '#892F54',
    spin: [[235, 255, 246], [45, 97, 119]],
};
