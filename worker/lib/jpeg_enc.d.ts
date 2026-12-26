declare function jpeg_enc(opts: object): Promise<{
  encode(data: Uint8ClampedArray, width: number, height: number, quality: number): Uint8Array | null;
}>;
export default jpeg_enc;
