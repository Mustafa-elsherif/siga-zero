import type measured from "../../docs/measured.json";

type Measured = typeof measured;
type Age = Measured["ages"][number];
const last = (m: Measured) => m.ages[m.ages.length - 1];
const per = (x: number) => Math.round(100 * x);
const corners = (a: Age) => per(a.first[0] + a.first[4] + a.first[20] + a.first[24]);
/** The eight eyes that lie beside a corner. */
const beside = (a: Age) => per([1, 3, 5, 9, 15, 19, 21, 23].reduce((t, i) => t + a.first[i], 0));
/** The age at which it liked the corners most. */
const fond = (m: Measured) => m.ages.reduce((a, b) => (corners(b) > corners(a) ? b : a));
const n = (x: number) => x.toLocaleString("en");
const boards = (m: Measured) => Math.round(m.endings.reduce((a, e) => a + e.boards, 0) / 1e6);
const side = (m: Measured, mine: number, theirs: number) =>
  m.endings.find((e) => e.mine === mine && e.theirs === theirs) ?? m.endings[0];
const tenth = (x: number) => (100 * x).toFixed(1).replace(/\.0$/, "");

const en = {
  rise: {
    title: "How it learned",
    text: (m: Measured) => [
      "It began by playing at random. Nobody showed it a game, a trick or a good place to stand. After every 600 games against itself it looked back at who had won, changed itself a little, and played again.",
      `The line is its strength after so many games, up to ${n(last(m).games)}. The flat lines are three players that never learn.`,
    ],
    games: "games played against itself",
    plain: {
      chance: "plays at random",
      greedy4: "looks four moves ahead",
      rollout800: "tries 800 games by chance for each move",
    },
    label: (ages: Age[]) =>
      `Its rating went from ${ages[0].rating} before any game to ${ages[ages.length - 1].rating} after ${n(ages[ages.length - 1].games)}.`,
    note: "Strength is an Elo rating with random play at nought: 200 points more wins three games in four. The bars show how unsure each one is.",
  },
  first: {
    title: "What it worked out alone",
    text: () => [
      "Where would it lay the very first stone? Larger dots are eyes that it likes more. At first all are the same to it.",
    ],
    age: (g: number) => (g === 0 ? "before any game" : `after ${n(g)} games`),
    label: (a: Age) =>
      `After ${n(a.games)} games the four corners have ${corners(a)}% of its choice, and the eight eyes beside them ${beside(a)}%.`,
    after: (m: Measured) => [
      `At first it came to love the corners, where a stone can never be caught between two others: after ${n(fond(m).games)} games they had ${corners(fond(m))}% of its choice. Then it changed its mind. Now ${beside(last(m))}% goes to the eight eyes beside the corners.`,
      `It also found that laying second is the better side: in its latest games against itself, whoever laid second won ${per(m.sides.second)}% and whoever laid first ${per(m.sides.first)}%. The one who lays second lays the last two stones, and moves first.`,
    ],
  },
  ends: {
    title: "Endings that are solved",
    text: (m: Measured) => [
      `When seven stones or fewer are left, nothing has to be guessed. Every such board, ${boards(m)} million of them, was worked out backwards from the end, so it is known who wins if neither side errs.`,
      `Four stones always beat two. With three against two, the two save themselves on ${tenth(side(m, 2, 3).even)}% of boards. With three against three, whoever is to move wins ${tenth(side(m, 3, 3).won)}% of them and the rest are nearly all even.`,
      `These boards are also an exam that it never studied for. At a glance, without looking ahead, it keeps what can be had on ${per(last(m).glance)}% of hard boards, where chance would keep ${per(last(m).by_chance)}%. When it may look ahead, it keeps it on ${tenth(last(m).think)}%.`,
      "Set up a board yourself and see what every move comes to: blue wins, red loses, and a dotted line leads to an even game.",
    ],
    go: "Set up an ending",
  },
  old: {
    title: "Where the game comes from",
    alt: "A drawing of five rows of five rounded squares. The letter a is in the middle of the top and bottom rows, and the letter b in the middle of the left and right columns. Below it says See'ga.",
    caption:
      "The board in Edward Lane's book on the Egyptians, 1836. In the game that he saw, the first four stones had to go in the eyes marked a and b.",
    text: [
      "Lane wrote it down in the 1830s. The holes are called eyes, he says, and the stones are called dogs. A board is made in the ground in a minute, and needs nothing that has to be bought.",
      "Boards like it are cut into the stones of temples, but nobody knows whether the masons left them or someone who came long after. It was written down in Sinai in 1890 and in Sudan in 1925, it is still played in Egypt, and the rules differ from place to place.",
    ],
  },
  limits: {
    title: "What to keep in mind",
    list: (m: Measured) => [
      "It is strong next to the players it was measured against. It has not been tested against masters of the game.",
      "It knows one set of rules. Where you live they may differ: some lay the first stones in fixed places, and some play on seven rows or nine.",
      "The end after fifty quiet moves is our own choice, so that no game goes on for ever. People at a board simply agree to stop.",
      `Before seven stones are left, what it says is a judgement and not a proof. Only the ${boards(m)} million endings are certain.`,
    ],
  },
  credits:
    "The sand is real: a photograph of ripples at Dakhla Oasis by Vyacheslav Argenberg (CC BY 4.0), seen from another place and with a patch smoothed and dug by computer. Lane's drawing is from the Travelers in the Middle East Archive (CC BY-SA 2.5). Everything runs in your browser, and nothing is sent anywhere.",
  code: "The code and how it was made",
  sand: "The photograph",
  book: "Lane's drawing",
};
export type Story = typeof en;

const ar: Story = {
  rise: {
    title: "كيف تعلّم",
    text: (m) => [
      "بدأ يلعب عشوائيًا. لم يره أحد لعبة ولا حيلة ولا موضعًا جيدًا. وبعد كل 600 لعبة ضد نفسه نظر إلى من فاز، وعدّل نفسه قليلًا، ثم لعب من جديد.",
      `الخط هو قوته بعد كل عدد من الألعاب، حتى ${n(last(m).games)} لعبة. والخطوط المستوية ثلاثة لاعبين لا يتعلمون أبدًا.`,
    ],
    games: "عدد الألعاب ضد نفسه",
    plain: {
      chance: "يلعب عشوائيًا",
      greedy4: "ينظر أربع نقلات إلى الأمام",
      rollout800: "يجرّب 800 لعبة عشوائية قبل كل نقلة",
    },
    label: (ages) =>
      `ارتفع تقييمه من ${ages[0].rating} قبل أي لعبة إلى ${ages[ages.length - 1].rating} بعد ${n(ages[ages.length - 1].games)} لعبة.`,
    note: "القوة هنا بتقييم إيلو، والصفر هو اللعب العشوائي: من يزيد 200 نقطة يفوز في ثلاث ألعاب من كل أربع. والخطوط الرأسية تبيّن مقدار الشك في كل تقييم.",
  },
  first: {
    title: "ما اكتشفه وحده",
    text: () => ["أين يضع أول حجر؟ كلما كبرت النقطة زاد ميله إلى تلك العين. في البداية كانت كلها عنده سواء."],
    age: (g) => (g === 0 ? "قبل أي لعبة" : `بعد ${n(g)} لعبة`),
    label: (a) =>
      `بعد ${n(a.games)} لعبة صار للأركان الأربعة ${corners(a)}٪ من اختياره، وللعيون الثماني المجاورة لها ${beside(a)}٪.`,
    after: (m) => [
      `أحب الأركان أولًا، فالحجر في الركن لا يمكن أن يُحصر بين حجرين: بعد ${n(fond(m).games)} لعبة كان لها ${corners(fond(m))}٪ من اختياره. ثم غيّر رأيه، فصار ${beside(last(m))}٪ من اختياره للعيون الثماني المجاورة للأركان.`,
      `واكتشف أيضًا أن من يضع ثانيًا أوفر حظًا: في آخر ألعابه ضد نفسه فاز من وضع ثانيًا في ${per(m.sides.second)}٪ منها، ومن وضع أولًا في ${per(m.sides.first)}٪. فالثاني يضع آخر حجرين ثم يتحرك أولًا.`,
    ],
  },
  ends: {
    title: "نهايات محلولة",
    text: (m) => [
      `حين يبقى سبعة أحجار أو أقل لا حاجة إلى التخمين. حُسبت كل الرقع الممكنة، وعددها ${boards(m)} مليون رقعة، رجوعًا من النهاية، فصار معروفًا من يفوز إن لم يخطئ أحد.`,
      `أربعة أحجار تغلب حجرين دائمًا. وفي ثلاثة ضد اثنين ينجو صاحب الاثنين في ${tenth(side(m, 2, 3).even)}٪ من الرقع. وفي ثلاثة ضد ثلاثة يفوز صاحب الدور في ${tenth(side(m, 3, 3).won)}٪، والباقي كله تقريبًا تعادل.`,
      `وهذه الرقع امتحان لم يذاكر له. بنظرة واحدة دون تفكير يحافظ على أفضل ما يمكن في ${per(last(m).glance)}٪ من الرقع الصعبة، والمصادفة وحدها تحافظ عليه في ${per(last(m).by_chance)}٪. وحين يُسمح له بالتفكير يحافظ عليه في ${tenth(last(m).think)}٪.`,
      "جهّز رقعة بنفسك وانظر إلى أين تنتهي كل نقلة: الأزرق فوز، والأحمر خسارة، والخط المنقط تعادل.",
    ],
    go: "جهّز نهاية",
  },
  old: {
    title: "من أين جاءت اللعبة",
    alt: "رسم لخمسة صفوف في كل منها خمسة مربعات مستديرة الأركان. الحرف a في منتصف الصفين العلوي والسفلي، والحرف b في منتصف العمودين الأيمن والأيسر، وتحته كلمة See'ga.",
    caption:
      "الرقعة في كتاب إدوارد لين عن المصريين، 1836. في اللعبة التي رآها كانت الأحجار الأربعة الأولى توضع في العيون المعلّمة بالحرفين a وb.",
    text: [
      "وصفها لين في ثلاثينيات القرن التاسع عشر، وقال إن الحفر تسمى عيونًا والأحجار تسمى كلابًا. تُصنع الرقعة في الأرض في دقيقة، ولا تحتاج إلى شيء يُشترى.",
      "وعلى أحجار المعابد رقع تشبهها محفورة، ولا يعرف أحد هل تركها البناؤون أم من جاء بعدهم بزمن طويل. وقد سُجلت في سيناء سنة 1890 وفي السودان سنة 1925، وما زالت تُلعب في مصر، وتختلف قواعدها من مكان إلى آخر.",
    ],
  },
  limits: {
    title: "ما ينبغي أن تعرفه",
    list: (m) => [
      "هو قوي مقارنةً باللاعبين الذين قيس بهم، ولم يُختبر أمام أساتذة اللعبة.",
      "يعرف صيغة واحدة من القواعد، وقد تختلف عندكم: فبعض الناس يضع الأحجار الأولى في أماكن ثابتة، وبعضهم يلعب على سبعة صفوف أو تسعة.",
      "انتهاء اللعبة بعد خمسين نقلة هادئة اختيار منا حتى لا تطول إلى الأبد. أما الناس فيتفقون على التوقف.",
      `قبل أن تبقى سبعة أحجار يكون كلامه تقديرًا لا برهانًا. المؤكد هو النهايات وحدها، وعددها ${boards(m)} مليون رقعة.`,
    ],
  },
  credits:
    "الرمل حقيقي: صورة لتموجاته في واحة الداخلة بعدسة فياتشيسلاف أرغنبرغ (CC BY 4.0)، نراها من موضع آخر، وفيها رقعة سُوّيت وحُفرت بالحاسوب. ورسم لين من أرشيف الرحالة في الشرق الأوسط (CC BY-SA 2.5). كل شيء يعمل داخل متصفحك ولا يُرسل منه شيء.",
  code: "الكود وكيف صُنع",
  sand: "الصورة",
  book: "رسم لين",
};
export const stories: Record<Tongue, Story> = { en, ar };
type Tongue = "en" | "ar";
