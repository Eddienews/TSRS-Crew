#pragma once
// Written by tools/make-crew.py from crews/*.json. Change those files instead.
namespace themes {
constexpr uint16_t antsInks0[]={0x58a2,0xda25,0xa143,0xfc4c,0xeb07,0xffff,0x10a3,0xfe4c};
constexpr uint16_t antsInks1[]={0x3902,0x9ac6,0x69e3,0xd48c,0xbba8,0xffff,0x10a3,0xfe4c};
constexpr uint16_t antsInks2[]={0x6a01,0xed04,0xbb82,0xff10,0xd443,0xffff,0x10a3,0xff98};
constexpr Outfit antsTeam[]={
    {"Ants",Drawn,0xa143,0xeb07,0xda25,0x58a2,0xda25,0x2b17,0x2b17,0,0,0,0,0,0xeb07,0xfc4c,{14,13,".ee.......ee.....e.....e.......e.....e........e...e........abbbbba......abbddbbba....abbbdbbbbba...abffbbbffba...abfgbbbfgba...acfgbbbfgca....acbbbbcca......hhaaaahh.......haaah....."},{8,7,"..aaa....accca..acdcca..acdcccaaaccccccc.acccaa...aaa..."},{0,0,""},antsInks0,nullptr,0},
    {"Ants",Drawn,0x69e3,0xbba8,0x9ac6,0x3902,0x9ac6,0x3d93,0x3d93,0,0,0,0,0,0xbba8,0xd48c,{14,13,".ee.......ee.....e.....e.......e.....e........e...e........abbbbba......abbddbbba....abbbdbbbbba...abffbbbffba...abfgbbbfgba...acfgbbbfgca....acbbbbcca......hhaaaahh.......haaah....."},{8,7,"..aaa....accca..acdcca..acdcccaaaccccccc.acccaa...aaa..."},{0,0,""},antsInks1,nullptr,0},
    {"Ants",Drawn,0xbb82,0xd443,0xed04,0x6a01,0xed04,0x2c49,0x2c49,0,0,0,0,0,0xd443,0xff10,{14,13,".ee.......ee.....e.....e.......e.....e........e...e........abbbbba......abbddbbba....abbbdbbbbba...abffbbbffba...abfgbbbfgba...acfgbbbfgca....acbbbbcca......hhaaaahh.......haaah....."},{8,7,"..aaa....accca..acdcca..acdcccaaaccccccc.acccaa...aaa..."},{0,0,""},antsInks2,nullptr,0}
};
constexpr uint16_t catsInks0[]={0x38e2,0xf446,0xc2c3,0xff9b,0xfcd3,0x1943,0xfe85,0xff94,0xf446,0xc2c3};
constexpr uint16_t catsInks1[]={0x2125,0x8cb4,0x5b2e,0xf7bf,0xfcd3,0x1943,0xfe85,0xff94,0x8cb4,0x5b2e};
constexpr uint16_t catsInks2[]={0x8bab,0xffbc,0xe58e,0xffff,0xfcd3,0x1943,0xfe85,0xff94,0xe58e,0xabc7};
constexpr Outfit catsTeam[]={
    {"Cats",Drawn,0x2b17,0xff9b,0xfe85,0x38e2,0xf446,0x2b17,0x2b17,0,0,0,0,0,0xf446,0xff9b,{12,12,".aa......aa..aba....aba..abeaggaeba..abbghggbba.ggggggggggggabbbbccbbbbaabbfbbbbfbbaabbfbbbbfbbaaccbbeebbccaabbbddddbbba.abbddddbba...aaaaaaaa.."},{6,9,".ii...iij...ii....ij....ii....iij....iii....jiii...iii"},{0,0,""},catsInks0,nullptr,0},
    {"Cats",Drawn,0xb9c5,0xf7bf,0xfe85,0x2125,0x8cb4,0xb9c5,0xb9c5,0,0,0,0,0,0x8cb4,0xf7bf,{12,12,".aa......aa..aba....aba..abeaggaeba..abbghggbba.ggggggggggggabbbbccbbbbaabbfbbbbfbbaabbfbbbbfbbaaccbbeebbccaabbbddddbbba.abbddddbba...aaaaaaaa.."},{6,9,".ii...iij...ii....ij....ii....iij....iii....jiii...iii"},{0,0,""},catsInks1,nullptr,0},
    {"Cats",Drawn,0x1c4b,0xe58e,0xfe85,0x8bab,0xffbc,0x1c4b,0x1c4b,0,0,0,0,0,0xe58e,0xf512,{12,12,".aa......aa..aba....aba..abeaggaeba..abbghggbba.ggggggggggggabbbbccbbbbaabbfbbbbfbbaabbfbbbbfbbaaccbbeebbccaabbbddddbbba.abbddddbba...aaaaaaaa.."},{6,9,".ii...iij...ii....ij....ii....iij....iii....jiii...iii"},{0,0,""},catsInks2,nullptr,0}
};
constexpr uint16_t noriInks0[]={0xf77c,0xcdf6,0x10a3,0xffbb,0xf345,0xfc4e,0x8c73,0xfd92};
constexpr Outfit noriTeam[]={
    {"Nori",Drawn,0x528b,0xf345,0xfccc,0x8c0f,0xf77c,0xf77c,0xf77c,0,0,0,0,0,0xc5d5,0xf345,{14,13,"....aee...........aeee............g.............g.........aaaaaaaaaa...aaaaaaaaaaaa..acccccccccca.eaccdccccdccaeeaccdccccdccaeeacfccddccfcae.acccccccccca..baaaaaaaaaab...bbbbbbbbbb.."},{0,0,""},{7,7,".eeeee.eeeaeeeeehaheeeaaaaaeeehaheeeeeaeee.eeeee."},noriInks0,nullptr,0}
};
}
#define CUSTOM_CREWS \
    {"Ants",Drawn,0xa143,0xeb07,0xda25,0x58a2,0xda25,0x2b17,0x2b17,0,0,0,0,0,0xeb07,0xfc4c,{14,13,".ee.......ee.....e.....e.......e.....e........e...e........abbbbba......abbddbbba....abbbdbbbbba...abffbbbffba...abfgbbbfgba...acfgbbbfgca....acbbbbcca......hhaaaahh.......haaah....."},{8,7,"..aaa....accca..acdcca..acdcccaaaccccccc.acccaa...aaa..."},{0,0,""},antsInks0,antsTeam,3}, \
    {"Cats",Drawn,0x2b17,0xff9b,0xfe85,0x38e2,0xf446,0x2b17,0x2b17,0,0,0,0,0,0xf446,0xff9b,{12,12,".aa......aa..aba....aba..abeaggaeba..abbghggbba.ggggggggggggabbbbccbbbbaabbfbbbbfbbaabbfbbbbfbbaaccbbeebbccaabbbddddbbba.abbddddbba...aaaaaaaa.."},{6,9,".ii...iij...ii....ij....ii....iij....iii....jiii...iii"},{0,0,""},catsInks0,catsTeam,3}, \
    {"Nori",Drawn,0x528b,0xf345,0xfccc,0x8c0f,0xf77c,0xf77c,0xf77c,0,0,0,0,0,0xc5d5,0xf345,{14,13,"....aee...........aeee............g.............g.........aaaaaaaaaa...aaaaaaaaaaaa..acccccccccca.eaccdccccdccaeeaccdccccdccaeeacfccddccfcae.acccccccccca..baaaaaaaaaab...bbbbbbbbbb.."},{0,0,""},{7,7,".eeeee.eeeaeeeeehaheeeaaaaaeeehaheeeeeaeee.eeeee."},noriInks0,noriTeam,1},
#define CUSTOM_CREW_NAMES {"Ants","Formigas","Hormigas"}, \
    {"Cats","Gatos","Gatos"},
