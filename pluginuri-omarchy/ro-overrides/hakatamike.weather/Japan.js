// Japanese seasonal calendar and theming helpers.
//
// 二十四節気 (24 solar terms) and 七十二候 (72 micro-seasons) follow the sun's
// apparent ecliptic longitude: a term every 15°, a micro-season every 5°,
// starting from 立春 at 315°. The low-precision solar formula below is good to
// about 0.01°, i.e. transitions land within roughly a quarter hour.

var SEKKI = [
  ["立春", "りっしゅん", "Începutul Primăverii"], ["雨水", "うすい", "Apele de Ploaie"], ["啓蟄", "けいちつ", "Trezirea Insectelor"],
  ["春分", "しゅんぶん", "Echinocțiul de Primăvară"], ["清明", "せいめい", "Lumină Pură"], ["穀雨", "こくう", "Ploaia Grânelor"],
  ["立夏", "りっか", "Începutul Verii"], ["小満", "しょうまん", "Plinătatea Mică"], ["芒種", "ぼうしゅ", "Spicul Grânelor"],
  ["夏至", "げし", "Solstițiul de Vară"], ["小暑", "しょうしょ", "Căldură Modestă"], ["大暑", "たいしょ", "Canicula Verii"],
  ["立秋", "りっしゅう", "Începutul Toamnei"], ["処暑", "しょしょ", "Sfârșitul Căldurii"], ["白露", "はくろ", "Rouă Albă"],
  ["秋分", "しゅうぶん", "Echinocțiul de Toamnă"], ["寒露", "かんろ", "Rouă Rece"], ["霜降", "そうこう", "Coborârea Brumei"],
  ["立冬", "りっとう", "Începutul Iernii"], ["小雪", "しょうせつ", "Ninsoare Ușoară"], ["大雪", "たいせつ", "Zăpadă Mare"],
  ["冬至", "とうじ", "Solstițiul de Iarnă"], ["小寒", "しょうかん", "Frig Modest"], ["大寒", "だいかん", "Gerul Mare"]
]

// 略本暦 names and readings, with short English renderings.
var KOU = [
  ["東風解凍", "はるかぜこおりをとく", "Vântul de est topește gheața"],
  ["黄鶯睍睆", "うぐいすなく", "Păsările cântărețe încep să cânte"],
  ["魚上氷", "うおこおりをいずる", "Peștii urcă de sub gheață"],
  ["土脉潤起", "つちのしょううるおいおこる", "Ploaia umezește pământul"],
  ["霞始靆", "かすみはじめてたなびく", "Ceața începe să se aștearnă"],
  ["草木萌動", "そうもくめばえいずる", "Iarba răsare, copacii înmuguresc"],
  ["蟄虫啓戸", "すごもりむしとをひらく", "Insectele ies din hibernare"],
  ["桃始笑", "ももはじめてさく", "Primele flori de piersic"],
  ["菜虫化蝶", "なむしちょうとなる", "Omizile devin fluturi"],
  ["雀始巣", "すずめはじめてすくう", "Vrăbiile își fac cuiburi"],
  ["桜始開", "さくらはじめてひらく", "Primii cireși înfloresc"],
  ["雷乃発声", "かみなりすなわちこえをはっす", "Tunet îndepărtat"],
  ["玄鳥至", "つばめきたる", "Rândunelele se întorc"],
  ["鴻雁北", "こうがんきたへかえる", "Gâștele sălbatice zboară spre nord"],
  ["虹始見", "にじはじめてあらわる", "Primele curcubeie"],
  ["葭始生", "あしはじめてしょうず", "Primele trestii încolțesc"],
  ["霜止出苗", "しもやんでなえいづる", "Ultima brumă, răsadurile cresc"],
  ["牡丹華", "ぼたんはなさく", "Bujorii înfloresc"],
  ["蛙始鳴", "かわずはじめてなく", "Broaștele încep să cânte"],
  ["蚯蚓出", "みみずいづる", "Râmele ies la suprafață"],
  ["竹笋生", "たけのこしょうず", "Lăstarii de bambus cresc"],
  ["蚕起食桑", "かいこおきてくわをはむ", "Viermii de mătase se hrănesc cu dud"],
  ["紅花栄", "べにばなさかう", "Șofrănelul înflorește"],
  ["麦秋至", "むぎのときいたる", "Grâul se coace"],
  ["螳螂生", "かまきりしょうず", "Călugărițele eclozează"],
  ["腐草為蛍", "くされたるくさほたるとなる", "Licuricii se ridică din iarbă"],
  ["梅子黄", "うめのみきばむ", "Prunele se îngălbenesc"],
  ["乃東枯", "なつかれくさかるる", "Plantele de vară se ofilesc"],
  ["菖蒲華", "あやめはなさく", "Irișii înfloresc"],
  ["半夏生", "はんげしょうず", "Plantele de solstițiu răsar"],
  ["温風至", "あつかぜいたる", "Bat vânturi calde"],
  ["蓮始開", "はすはじめてひらく", "Primele flori de lotus"],
  ["鷹乃学習", "たかすなわちわざをなす", "Șoimii tineri învață să zboare"],
  ["桐始結花", "きりはじめてはなをむすぶ", "Arborii Paulownia dau semințe"],
  ["土潤溽暑", "つちうるおうてむしあつし", "Pământ jilav, aer umed"],
  ["大雨時行", "たいうときどきにふる", "Uneori cad ploi mari"],
  ["涼風至", "すづかぜいたる", "Bat vânturi răcoroase"],
  ["寒蝉鳴", "ひぐらしなく", "Cicadele cântă seara"],
  ["蒙霧升降", "ふかききりまとう", "Coboară ceață deasă"],
  ["綿柎開", "わたのはなしべひらく", "Capsulele de bumbac se deschid"],
  ["天地始粛", "てんちはじめてさむし", "Arșița începe să se potolească"],
  ["禾乃登", "こくものすなわちみのる", "Orezul se coace"],
  ["草露白", "くさのつゆしろし", "Rouă albă pe iarbă"],
  ["鶺鴒鳴", "せきれいなく", "Codobaturile cântă"],
  ["玄鳥去", "つばめさる", "Rândunelele pleacă"],
  ["雷乃収声", "かみなりすなわちこえをおさむ", "Tunetul amuțește"],
  ["蟄虫坏戸", "むしかくれてとをふさぐ", "Insectele își închid vizuinile"],
  ["水始涸", "みずはじめてかる", "Câmpurile se usucă"],
  ["鴻雁来", "こうがんきたる", "Gâștele sălbatice revin"],
  ["菊花開", "きくのはなひらく", "Crizantemele înfloresc"],
  ["蟋蟀在戸", "きりぎりすとにあり", "Greierii cântă la prag"],
  ["霜始降", "しもはじめてふる", "Prima brumă"],
  ["霎時施", "こさめときどきふる", "Uneori cad ploi ușoare"],
  ["楓蔦黄", "もみじつたきばむ", "Arțarii și iedera se colorează"],
  ["山茶始開", "つばきはじめてひらく", "Cameliile înfloresc"],
  ["地始凍", "ちはじめてこおる", "Pământul începe să înghețe"],
  ["金盞香", "きんせんかさく", "Narcisele înfloresc"],
  ["虹蔵不見", "にじかくれてみえず", "Curcubeiele dispar"],
  ["朔風払葉", "きたかぜこのはをはらう", "Vântul de nord scutură frunzele"],
  ["橘始黄", "たちばなはじめてきばむ", "Citricele sălbatice se îngălbenesc"],
  ["閉塞成冬", "そらさむくふゆとなる", "Cer rece, iarna se așază"],
  ["熊蟄穴", "くまあなにこもる", "Urșii se retrag în bârloguri"],
  ["鱖魚群", "さけのうおむらがる", "Somonii urcă pe râuri"],
  ["乃東生", "なつかれくさしょうず", "Vlăstarii de iarnă încolțesc"],
  ["麋角解", "おおしかのつのおつる", "Cerbii își leapădă coarnele"],
  ["雪下出麦", "ゆきわたりてむぎいづる", "Grâul încolțește sub zăpadă"],
  ["芹乃栄", "せりすなわちさかう", "Pătrunjelul de apă înverzește"],
  ["水泉動", "しみずあたたかをふくむ", "Izvoarele se dezgheață"],
  ["雉始雊", "きじはじめてなく", "Fazanii încep să strige"],
  ["款冬華", "ふきのはなさく", "Captalanii înmuguresc"],
  ["水沢腹堅", "さわみずこおりつめる", "Gheața se îngroașă pe râuri"],
  ["鶏始乳", "にわとりはじめてとやにつく", "Găinile încep să ouă"]
]

function solarLongitude(ms) {
  var d = Number(ms) / 86400000 + 2440587.5 - 2451545.0
  var rad = Math.PI / 180
  var g = (357.529 + 0.98560028 * d) * rad
  var q = 280.459 + 0.98564736 * d
  var l = q + 1.915 * Math.sin(g) + 0.020 * Math.sin(2 * g)
  return ((l % 360) + 360) % 360
}

// Current term and micro-season; index 0 is 立春 / 東風解凍.
function season(ms) {
  var offset = (solarLongitude(ms) - 315 + 360) % 360
  var term = Math.floor(offset / 15) % 24, kou = Math.floor(offset / 5) % 72
  return {
    term: term, kou: kou,
    termJa: SEKKI[term][0], termKana: SEKKI[term][1], termEn: SEKKI[term][2],
    kouJa: KOU[kou][0], kouKana: KOU[kou][1], kouEn: KOU[kou][2],
    phase: ["初候", "次候", "末候"][kou % 3]
  }
}

function seasonLabel(ms, lang) {
  var s = season(ms)
  return lang === "ja" ? s.termJa + " · " + s.phase + " " + s.kouJa + "（" + s.kouKana + "）"
                       : s.termEn + " " + s.termJa + " · " + s.kouEn
}

// Backdrop mode: live weather wins, otherwise the season (by JST month).
function skyMode(code, ms) {
  var c = parseInt(String(code), 10)
  if (c >= 95 && c <= 99) return "thunder"
  if ((c >= 71 && c <= 77) || c === 85 || c === 86) return "snow"
  if ((c >= 51 && c <= 67) || (c >= 80 && c <= 82)) return "rain"
  if (c === 45 || c === 48) return "fog"
  var month = new Date(Number(ms) + 9 * 3600000).getUTCMonth() + 1
  if (month >= 3 && month <= 5) return "sakura"
  if (month >= 6 && month <= 8) return "fireflies"
  if (month >= 9 && month <= 11) return "momiji"
  return "yuki"
}

// Single kanji for the hanko seal.
function conditionKanji(code) {
  var c = parseInt(String(code), 10)
  if (isNaN(c)) return "天"
  if (c >= 95) return "雷"
  if ((c >= 71 && c <= 77) || c === 85 || c === 86) return "雪"
  if (c >= 51) return "雨"
  if (c === 45 || c === 48) return "霧"
  if (c === 3) return "曇"
  return "晴"
}

// Romaji reading and English meaning for each seal kanji.
var SEAL_MEANINGS = {
  "晴": ["senin", "cer clar"], "曇": ["înnorat", "nori"], "雨": ["ploaie", "ploios"], "雪": ["ninsoare", "zăpadă"],
  "雷": ["furtună", "tunet"], "霧": ["ceață", "cețos"], "天": ["cer", "vreme"]
}
function sealCaption(kanji) {
  var m = SEAL_MEANINGS[kanji]
  return m ? m[0] + " · " + m[1] : ""
}

// Deterministic 0..1 noise so particles differ without Math.random churn.
function noise(index, salt) {
  var x = Math.sin((Number(index) + 1) * 12.9898 + Number(salt || 0) * 78.233) * 43758.5453
  return x - Math.floor(x)
}

if (typeof module !== "undefined") module.exports = { SEKKI, KOU, solarLongitude, season, seasonLabel, skyMode, conditionKanji, sealCaption, noise }

// ---- Moon phase (Meeus, low precision: age within about 0.1 day).
// Classical names cover the famous nights after full moon (十六夜 … 更待月).
var MOON_NAMES = [
  [1.5, "新月", "Lună nouă"], [4.5, "三日月", "Semilună"], [8.5, "上弦の月", "Primul pătrar"],
  [11.5, "十日月", "Lună în creștere"], [12.5, "十三夜", "Noaptea a 13-a"],
  [13.5, "小望月", "Aproape plină"], [14.8, "満月", "Lună plină"], [15.8, "十六夜", "În descreștere"],
  [16.8, "立待月", "Lună în descreștere"], [17.8, "居待月", "Lună în descreștere"],
  [18.8, "寝待月", "Lună târzie"], [19.8, "更待月", "Lună de miez de noapte"],
  [21.5, "二十日月", "Lună în scădere"], [23.5, "下弦の月", "Ultimul pătrar"],
  [28.0, "有明月", "Lună de zori"], [30, "新月", "Lună nouă"]
]
function moonPhase(ms) {
  var rad = Math.PI / 180
  var t = (Number(ms) / 86400000 + 2440587.5 - 2451545) / 36525
  var d = (297.8501921 + 445267.1114034 * t) * rad
  var m = (357.5291092 + 35999.0502909 * t) * rad
  var mp = (134.9633964 + 477198.8675055 * t) * rad
  var i = 180 - d / rad - 6.289 * Math.sin(mp) + 2.100 * Math.sin(m) - 1.274 * Math.sin(2 * d - mp)
          - 0.658 * Math.sin(2 * d) - 0.214 * Math.sin(2 * mp) - 0.110 * Math.sin(d)
  var elongation = (((180 - i) % 360) + 360) % 360
  var age = elongation / 360 * 29.530589
  var name = MOON_NAMES[MOON_NAMES.length - 1]
  for (var k = 0; k < MOON_NAMES.length; k++) if (age < MOON_NAMES[k][0]) { name = MOON_NAMES[k]; break }
  return { age: age, phase: elongation / 360, fraction: (1 - Math.cos(elongation * rad)) / 2,
           waxing: elongation < 180, ja: name[1], en: name[2] }
}
if (typeof module !== "undefined") module.exports.moonPhase = moonPhase
