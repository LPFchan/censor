declare const UPNG: {
  decode(buf: ArrayBuffer): { width: number; height: number };
  toRGBA8(img: { width: number; height: number }): ArrayBuffer[];
  encode(imgs: ArrayBuffer[], w: number, h: number, cnum: number): ArrayBuffer;
};
export default UPNG;
